#include "i18n.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <unordered_map>

namespace battle::i18n {
char32_t decodeUtf8(std::string_view text, size_t& pos) {
  if (pos >= text.size())
    return 0;
  const auto at = [&](size_t i) { return pos + i < text.size() ? uint8_t(text[pos + i]) : uint8_t(0); };
  const auto more = [&](size_t count) {
    for (size_t i = 1; i <= count; ++i)
      if ((at(i) & 0xC0) != 0x80)
        return false;
    return true;
  };
  const uint8_t lead = at(0);
  char32_t c = lead;
  size_t extra = 0;
  if (lead >= 0x80) {
    extra = (lead & 0xE0) == 0xC0 ? 1 : (lead & 0xF0) == 0xE0 ? 2 : (lead & 0xF8) == 0xF0 ? 3 : 0;
    c = extra ? lead & (0x3Fu >> extra) : 0;
    if (extra && more(extra))
      for (size_t i = 1; i <= extra; ++i)
        c = c << 6 | (at(i) & 0x3Fu);
    else
      extra = 0;
    // Longer than necessary, or half of a pair that only UTF-16 knows.
    constexpr char32_t least[]{0x80, 0x80, 0x800, 0x10000};
    if (!extra || c < least[extra] || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) {
      ++pos;
      return '?';
    }
  }
  pos += extra + 1;
  return c;
}
void popUtf8(std::string& text) {
  while (!text.empty() && (uint8_t(text.back()) & 0xC0) == 0x80)
    text.pop_back();
  if (!text.empty())
    text.pop_back();
}

namespace {
struct Hash {
  using is_transparent = void;
  size_t operator()(std::string_view text) const noexcept { return std::hash<std::string_view>{}(text); }
};
using Table = std::unordered_map<std::string, std::string, Hash, std::equal_to<>>;

struct State {
  std::vector<Language> languages{{"en", "English"}};
  std::vector<std::pair<std::string, std::filesystem::path>> files;  // with the language of each
  std::string active = "en";
  Table texts;  // in the active language
};
State& state() {
  static State s;
  return s;
}

// "zh_CN.UTF-8" and "zh-cn" are the same language.
std::string plainTag(std::string_view tag) {
  std::string result;
  for (const char c : tag.substr(0, tag.find_first_of(".@")))
    if (!std::isspace(static_cast<unsigned char>(c)))
      result += c == '_' ? '-' : char(std::tolower(static_cast<unsigned char>(c)));
  return result;
}
// A language in the region or script that was asked for, else in any.
std::string_view matching(std::string_view wanted) {
  auto tag = plainTag(wanted);
  if (tag == "zh" || tag.starts_with("zh-hans") || tag == "zh-sg")
    tag = "zh-cn";
  else if (tag.starts_with("zh-hant") || tag == "zh-hk" || tag == "zh-mo")
    tag = "zh-tw";
  const auto primary = [](std::string_view code) { return code.substr(0, code.find('-')); };
  const auto& list = state().languages;
  for (const auto& language : list)
    if (plainTag(language.code) == tag)
      return language.code;
  for (const auto& language : list)
    if (primary(plainTag(language.code)) == primary(tag))
      return language.code;
  return {};
}
std::string contents(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
std::string unescape(std::string_view text) {
  std::string result;
  for (size_t i = 0; i < text.size(); ++i) {
    const char next = text[i] == '\\' && i + 1 < text.size() ? text[i + 1] : '\0';
    if (next == 'n' || next == 't' || next == '\\') {
      result += next == 'n' ? '\n' : next == 't' ? '\t' : '\\';
      ++i;
    } else
      result += text[i];
  }
  return result;
}

}  // namespace

ParsedPack parsePack(std::string_view content) {
  ParsedPack result;
  if (content.starts_with("\xEF\xBB\xBF"))
    content.remove_prefix(3);
  while (!content.empty()) {
    const size_t end = std::min(content.find('\n'), content.size());
    auto line = content.substr(0, end);
    content.remove_prefix(std::min(end + 1, content.size()));
    if (line.ends_with('\r'))
      line.remove_suffix(1);
    const size_t cut = line.find(" = ");
    if (cut == line.npos || !cut || line.starts_with('#'))
      continue;
    const auto key = line.substr(0, cut), value = line.substr(cut + 3);
    if (key == "@code")
      result.code = value;
    else if (key == "@name")
      result.name = value;
    else
      result.entries.emplace_back(unescape(key), unescape(value));
  }
  return result;
}

void open(const std::filesystem::path& folder) {
  auto& s = state();
  s = State{};
  std::error_code error;
  std::vector<std::filesystem::path> found;
  for (const auto& entry : std::filesystem::directory_iterator(folder, error))
    if (entry.is_regular_file(error) && entry.path().extension() == ".lang")
      found.push_back(entry.path());
  // The texts of one language may stand in several files.
  std::ranges::sort(found);
  for (const auto& file : found) {
    const auto pack = parsePack(contents(file));
    if (pack.code.empty())
      continue;
    s.files.emplace_back(pack.code, file);
    if (std::ranges::find(s.languages, pack.code, &Language::code) == s.languages.end())
      s.languages.push_back({pack.code, pack.name.empty() ? pack.code : pack.name});
  }
}
std::span<const Language> available() { return state().languages; }
std::string_view code() { return state().active; }

bool select(std::string_view tag) {
  auto& s = state();
  const auto found = matching(tag);
  s.active = found.empty() ? "en" : std::string(found);
  s.texts.clear();
  for (const auto& [language, file] : s.files) {
    if (language != s.active)
      continue;
    // The first file that has a text decides.
    for (auto& [key, value] : parsePack(contents(file)).entries)
      s.texts.try_emplace(std::move(key), std::move(value));
  }
  return !found.empty();
}

std::string_view tr(std::string_view english) {
  const auto& texts = state().texts;
  const auto found = texts.find(english);
  return found == texts.end() ? english : std::string_view(found->second);
}
}  // namespace battle::i18n
