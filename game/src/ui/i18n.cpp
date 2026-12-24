#include "i18n.hpp"
#include "phrases.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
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
  Table exact, known;  // the catalogue, and finished texts
  std::string place;
  std::set<std::string, std::less<>> special;  // texts that mean something else in some place
  Phrases phrases;
  std::vector<std::string> names;
  int effort = 0;  // left for the present text
  bool watching = false;
  std::set<std::string> missing;
  std::vector<std::string> guesses;  // unknown words taken for names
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

bool letters(std::string_view text) {
  return std::ranges::any_of(text, [](unsigned char c) { return std::isalpha(c); });
}
// Whether a text has words, not only units, points of the compass and [keys].
bool words(std::string_view text) {
  int run = 0;
  bool key = false;
  for (const unsigned char c : text) {
    key = c == '[' || (key && c != ']');
    run = !key && std::isalpha(c) ? run + 1 : 0;
    if (run > 2 || (run == 2 && std::islower(c)))
      return true;
  }
  return false;
}
// Texts from a catalogue come back here when they are drawn, some of them
// with an English part behind.
bool translated(std::string_view text) {
  return std::ranges::any_of(text, [](unsigned char c) { return c >= 0xE3 && c <= 0xED; });
}
// The place of the next gap between two parts of a line, such as "   /   ".
std::pair<size_t, size_t> separator(std::string_view text) {
  for (size_t at = 0; (at = text.find(' ', at)) != text.npos;) {
    const size_t end = std::min(text.find_first_not_of(" /", at), text.size());
    if (std::count(text.begin() + ptrdiff_t(at), text.begin() + ptrdiff_t(end), ' ') > 1)
      return {at, end};
    at = end;
  }
  return {text.npos, text.npos};
}
bool kept(std::string_view text) {
  const auto& names = state().names;
  return std::ranges::find(names, text) != names.end();
}
void note(std::string_view text) {
  if (auto& s = state(); s.watching && words(text))
    s.missing.emplace(text);
}
std::optional<std::string> whole(std::string_view text, int depth = 0);

std::optional<std::string> part(std::string_view text, int depth) {
  if (number(text) || kept(text))
    return std::string(text);
  // Only a text that is in the catalogue as it stands reaches over several
  // parts of a line.
  if (separator(text).first != text.npos) {
    const auto& exact = state().exact;
    const auto found = exact.find(text);
    return found != exact.end() ? std::optional(found->second) : std::nullopt;
  }
  if (auto found = whole(text, depth))
    return found;
  // A single unknown word may be the name of someone who has left. Anything
  // longer means that this is not the right pattern.
  if (!std::isupper(static_cast<unsigned char>(text[0])) || !std::ranges::all_of(text, [](unsigned char c) { return std::isalnum(c); }))
    return {};
  state().guesses.emplace_back(text);
  return std::string(text);
}
std::optional<std::string> whole(std::string_view text, int depth) {
  auto& s = state();
  if (const auto found = s.exact.find(text); found != s.exact.end())
    return found->second;
  if (depth > 3)
    return {};
  if (auto found = s.phrases.find(text, [depth](std::string_view inside) { return part(inside, depth + 1); }, s.effort))
    return found;
  // A plain amount, such as "12 wood".
  if (const auto space = text.find(' '); space != text.npos && number(text.substr(0, space)))
    if (auto rest = whole(text.substr(space + 1), depth + 1))
      return std::string(text.substr(0, space + 1)) + *rest;
  return {};
}
std::string translation(std::string_view text) {
  if (!letters(text) || kept(text))
    return std::string(text);
  const bool done = translated(text);
  if (!done) {
    auto& guesses = state().guesses;
    guesses.clear();
    if (auto found = whole(text)) {
      for (const auto& guess : guesses)
        if (found->contains(guess))
          note(guess);
      return *found;
    }
  }
  const auto [from, to] = separator(text);
  if (from == text.npos) {
    if (!done)
      note(text);
    return std::string(text);
  }
  return translation(text.substr(0, from)) + std::string(text.substr(from, to - from)) + translation(text.substr(to));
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
  s.exact.clear();
  s.known.clear();
  s.special.clear();
  s.phrases.clear();
  for (const auto& [language, file] : s.files) {
    if (language != s.active)
      continue;
    // The first file that has a text decides.
    for (auto& [key, value] : parsePack(contents(file)).entries) {
      if (!s.exact.try_emplace(key, value).second)
        continue;
      if (const auto at = key.find(" @ "); at != key.npos)
        s.special.insert(key.substr(0, at));
      else
        s.phrases.add(key, value);
    }
  }
  s.phrases.arrange();
  return !found.empty();
}

void keep(std::span<const std::string> names) {
  auto& s = state();
  if (std::ranges::equal(s.names, names))
    return;
  s.names.assign(names.begin(), names.end());
  s.known.clear();
}
void place(std::string_view heading) { state().place = heading; }
std::string_view tr(std::string_view english) {
  auto& s = state();
  if (s.exact.empty() || english.empty())
    return english;
  if (s.special.contains(english) && !kept(english))
    if (const auto own = s.exact.find(std::string(english) + " @ " + s.place); own != s.exact.end())
      return own->second;
  auto found = s.known.find(english);
  if (found == s.known.end()) {
    s.effort = Phrases::patience;
    found = s.known.emplace(english, translation(english)).first;
  }
  return found->second;
}
void refresh() {
  if (auto& s = state(); s.known.size() > 4096)
    s.known.clear();
}
void watch() { state().watching = true; }
std::vector<std::string> missing() { return {state().missing.begin(), state().missing.end()}; }
}  // namespace battle::i18n
