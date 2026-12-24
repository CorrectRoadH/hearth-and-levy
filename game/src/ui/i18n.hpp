#pragma once
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Every text is written in English and translated where it is drawn. What a
// match says, saves or sends, and the names of controls for checks and MCP
// clients, never depend on the language.
namespace battle::i18n {
struct Language {
  std::string code, name;  // such as "zh-CN", and what its speakers call it
};

// Reads the character at `pos` and moves on. A damaged byte counts as '?'.
char32_t decodeUtf8(std::string_view text, size_t& pos);
// Removes the last character.
void popUtf8(std::string& text);

// Finds the catalogues of a folder. English comes first and needs none.
void open(const std::filesystem::path& folder);
std::span<const Language> available();
// Takes tags such as "zh-CN", "zh-Hans-CN" and "zh_CN.UTF-8". Without a
// catalogue that fits, everything stays in English and the answer is false.
bool select(std::string_view tag);
std::string_view code();

// Names that nobody translates, above all those of the players. They stay as
// they are, alone and inside of a text.
void keep(std::span<const std::string> names);
// The heading of the page that is being drawn. A word that means something
// else there has an entry of its own, such as "Fine @ Town leader".
void place(std::string_view heading);
// The text in the chosen language, or the same text if there is none. The
// result lasts until `refresh`, `select` or `keep`.
std::string_view tr(std::string_view english);
// Between two pictures, forgets texts that may never return.
void refresh();
// Notes from now on what was drawn without a translation.
void watch();
std::vector<std::string> missing();

// One file: "English = Translation" on each line, '#' in front of remarks,
// and @code and @name for the language.
struct ParsedPack {
  std::string code, name;
  std::vector<std::pair<std::string, std::string>> entries;
};
ParsedPack parsePack(std::string_view content);
}  // namespace battle::i18n
