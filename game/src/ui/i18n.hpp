#pragma once
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace battle::i18n {

struct Language {
  std::string code;
  std::string name;
};

// Decodes one UTF-8 code point starting at index `pos`, advancing `pos`.
// Invalid byte sequences consume one byte and return '?'.
uint32_t decodeUtf8(std::string_view text, size_t& pos);

// Removes the last UTF-8 code point from `text`.
void popUtf8(std::string& text);

// Discovers `.lang` files in `langDir` and selects the active language:
//   forceEnglish -> "en" (used by --smoke)
//   cliLang      -> explicit --lang override (not persisted)
//   saved        -> persisted user choice in userDataDir()/HearthAndLevy/language.txt
//   system       -> platform::systemLocale() matched against discovered languages
//   fallback     -> "en"
void init(const std::filesystem::path& langDir, std::string_view cliLang = {}, bool forceEnglish = false);

// Resets to built-in English (useful for deterministic unit tests).
void reset();

std::string_view code();
std::string_view languageName();
const std::vector<Language>& available();

bool select(std::string_view langCode, bool persist = true);
void cycle();

// Translates a static English UI string. Returns `english` unchanged when
// the active locale is English or no translation exists.
std::string_view tr(std::string_view english);

// Translates a std::format template and formats arguments safely.
// Falls back to the English template if a translation has invalid format syntax.
template <class... Args>
std::string trf(std::string_view fmt, const Args&... args) {
  const std::string_view pattern = tr(fmt);
  try {
    return std::vformat(pattern, std::make_format_args(args...));
  } catch (const std::format_error&) {
    return std::vformat(fmt, std::make_format_args(args...));
  }
}

// Parses a `.lang` buffer into metadata and key->value entries (exposed for unit tests).
struct ParsedPack {
  std::string code;
  std::string name;
  std::vector<std::pair<std::string, std::string>> entries;
};
ParsedPack parsePack(std::string_view content);

}  // namespace battle::i18n
