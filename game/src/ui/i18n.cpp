#include "ui/i18n.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <unordered_map>

namespace battle::i18n {

uint32_t decodeUtf8(std::string_view text, size_t& pos) {
  if (pos >= text.size()) return 0;
  const uint8_t b0 = uint8_t(text[pos]);
  if (b0 < 0x80) {
    ++pos;
    return b0;
  }
  auto cont = [&](size_t idx) -> bool { return idx < text.size() && (uint8_t(text[idx]) & 0xC0) == 0x80; };
  if ((b0 & 0xE0) == 0xC0 && cont(pos + 1)) {
    uint32_t cp = ((uint32_t(b0 & 0x1F) << 6) | uint32_t(uint8_t(text[pos + 1]) & 0x3F));
    if (cp >= 0x80) {
      pos += 2;
      return cp;
    }
  } else if ((b0 & 0xF0) == 0xE0 && cont(pos + 1) && cont(pos + 2)) {
    uint32_t cp = (uint32_t(b0 & 0x0F) << 12) | (uint32_t(uint8_t(text[pos + 1]) & 0x3F) << 6) |
                  uint32_t(uint8_t(text[pos + 2]) & 0x3F);
    if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
      pos += 3;
      return cp;
    }
  } else if ((b0 & 0xF8) == 0xF0 && cont(pos + 1) && cont(pos + 2) && cont(pos + 3)) {
    uint32_t cp = (uint32_t(b0 & 0x07) << 18) | (uint32_t(uint8_t(text[pos + 1]) & 0x3F) << 12) |
                  (uint32_t(uint8_t(text[pos + 2]) & 0x3F) << 6) | uint32_t(uint8_t(text[pos + 3]) & 0x3F);
    if (cp >= 0x10000 && cp <= 0x10FFFF) {
      pos += 4;
      return cp;
    }
  }
  ++pos;
  return '?';
}

void popUtf8(std::string& text) {
  while (!text.empty() && (uint8_t(text.back()) & 0xC0) == 0x80) text.pop_back();
  if (!text.empty()) text.pop_back();
}

namespace {

struct StringHash {
  using is_transparent = void;
  size_t operator()(std::string_view s) const noexcept { return std::hash<std::string_view>{}(s); }
  size_t operator()(const std::string& s) const noexcept { return std::hash<std::string_view>{}(s); }
};

struct Pack {
  std::string code;
  std::string name;
  std::filesystem::path file;
};

struct State {
  std::vector<Language> list{{"en", "English"}};
  std::vector<Pack> packs;
  std::string activeCode = "en";
  std::string activeName = "English";
  std::unordered_map<std::string, std::string, StringHash, std::equal_to<>> table;
};

State& state() {
  static State s;
  return s;
}

std::string normalizeTag(std::string_view raw) {
  std::string out;
  for (unsigned char c : raw) {
    if (c == '.' || c == '@') break;
    if (c == '_') out.push_back('-');
    else if (!std::isspace(c)) out.push_back(char(std::tolower(c)));
  }
  return out;
}

std::string unescape(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      char n = s[++i];
      if (n == 'n') out.push_back('\n');
      else if (n == 't') out.push_back('\t');
      else if (n == '\\') out.push_back('\\');
      else {
        out.push_back('\\');
        out.push_back(n);
      }
    } else {
      out.push_back(s[i]);
    }
  }
  return out;
}

std::filesystem::path preferenceFile() {
  auto root = platform::userDataDir();
  if (root.empty()) return {};
  return root / "HearthAndLevy" / "language.txt";
}

std::string loadSavedPreference() {
  auto file = preferenceFile();
  if (file.empty()) return {};
  std::ifstream in(file);
  std::string line;
  if (!std::getline(in, line)) return {};
  while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
  return line;
}

void savePreference(std::string_view langCode) {
  auto file = preferenceFile();
  if (file.empty()) return;
  std::error_code ec;
  std::filesystem::create_directories(file.parent_path(), ec);
  std::ofstream out(file, std::ios::trunc);
  if (out) out << langCode << '\n';
}

std::string readFileText(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return {};
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

const Pack* findBestMatch(std::string_view requested) {
  auto& s = state();
  const std::string norm = normalizeTag(requested);
  if (norm.empty() || norm == "en" || norm.starts_with("en-") || norm == "c" || norm == "posix") return nullptr;
  // 1. Exact normalized match.
  for (const auto& p : s.packs)
    if (normalizeTag(p.code) == norm) return &p;
  // 2. Script/region aliases (e.g. zh-hans-cn / zh-hans / zh-sg -> zh-CN, zh-hant-* -> zh-TW).
  if (norm == "zh" || norm.starts_with("zh-hans") || norm == "zh-sg") {
    for (const auto& p : s.packs)
      if (normalizeTag(p.code) == "zh-cn") return &p;
  }
  if (norm.starts_with("zh-hant") || norm == "zh-hk" || norm == "zh-mo") {
    for (const auto& p : s.packs)
      if (normalizeTag(p.code) == "zh-tw") return &p;
  }
  // 3. Primary language subtag prefix match (e.g. fr-FR -> fr).
  const auto dash = norm.find('-');
  const std::string_view primary = dash == std::string::npos ? std::string_view(norm) : std::string_view(norm).substr(0, dash);
  for (const auto& p : s.packs) {
    const std::string pn = normalizeTag(p.code);
    const auto pd = pn.find('-');
    const std::string_view pp = pd == std::string::npos ? std::string_view(pn) : std::string_view(pn).substr(0, pd);
    if (pp == primary) return &p;
  }
  return nullptr;
}

}  // namespace

ParsedPack parsePack(std::string_view content) {
  ParsedPack result;
  if (content.size() >= 3 && uint8_t(content[0]) == 0xEF && uint8_t(content[1]) == 0xBB && uint8_t(content[2]) == 0xBF)
    content.remove_prefix(3);
  size_t pos = 0;
  while (pos < content.size()) {
    size_t end = content.find('\n', pos);
    if (end == std::string_view::npos) end = content.size();
    std::string_view line = content.substr(pos, end - pos);
    pos = end + 1;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    if (line.empty() || line.front() == '#') continue;
    const size_t sep = line.find(" = ");
    if (sep == std::string_view::npos) continue;
    std::string_view key = line.substr(0, sep);
    std::string_view val = line.substr(sep + 3);
    if (key == "@code") result.code = std::string(val);
    else if (key == "@name") result.name = std::string(val);
    else if (!key.empty()) result.entries.emplace_back(unescape(key), unescape(val));
  }
  return result;
}

void reset() {
  auto& s = state();
  s.list = {{"en", "English"}};
  s.packs.clear();
  s.activeCode = "en";
  s.activeName = "English";
  s.table.clear();
}

void init(const std::filesystem::path& langDir, std::string_view cliLang, bool forceEnglish) {
  reset();
  auto& s = state();
  std::error_code ec;
  if (!langDir.empty() && std::filesystem::is_directory(langDir, ec)) {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(langDir, ec)) {
      if (entry.is_regular_file(ec) && entry.path().extension() == ".lang") files.push_back(entry.path());
    }
    std::ranges::sort(files);
    for (const auto& file : files) {
      auto parsed = parsePack(readFileText(file));
      std::string packCode = parsed.code.empty() ? file.stem().string() : parsed.code;
      std::string packName = parsed.name.empty() ? packCode : parsed.name;
      if (normalizeTag(packCode) == "en") continue;
      s.packs.push_back({packCode, packName, file});
      s.list.push_back({packCode, packName});
    }
  }
  if (forceEnglish) return;
  if (!cliLang.empty()) {
    select(cliLang, false);
    return;
  }
  if (auto saved = loadSavedPreference(); !saved.empty()) {
    select(saved, false);
    return;
  }
  select(platform::systemLocale(), false);
}

std::string_view code() { return state().activeCode; }
std::string_view languageName() { return state().activeName; }
const std::vector<Language>& available() { return state().list; }

bool select(std::string_view langCode, bool persist) {
  auto& s = state();
  const std::string norm = normalizeTag(langCode);
  if (norm.empty() || norm == "en" || norm.starts_with("en-") || norm == "c" || norm == "posix") {
    s.activeCode = "en";
    s.activeName = "English";
    s.table.clear();
    if (persist) savePreference("en");
    return true;
  }
  const Pack* pack = findBestMatch(langCode);
  if (!pack) {
    s.activeCode = "en";
    s.activeName = "English";
    s.table.clear();
    return false;
  }
  auto parsed = parsePack(readFileText(pack->file));
  s.table.clear();
  s.table.reserve(parsed.entries.size() * 2);
  for (auto& [k, v] : parsed.entries) s.table.insert_or_assign(std::move(k), std::move(v));
  s.activeCode = pack->code;
  s.activeName = pack->name;
  if (persist) savePreference(pack->code);
  return true;
}

void cycle() {
  auto& s = state();
  if (s.list.size() <= 1) return;
  size_t idx = 0;
  for (size_t i = 0; i < s.list.size(); ++i)
    if (s.list[i].code == s.activeCode) {
      idx = i;
      break;
    }
  const auto& next = s.list[(idx + 1) % s.list.size()];
  select(next.code, true);
}

std::string_view tr(std::string_view english) {
  const auto& s = state();
  if (s.table.empty() || english.empty()) return english;
  if (auto it = s.table.find(english); it != s.table.end()) return it->second;
  return english;
}

}  // namespace battle::i18n
