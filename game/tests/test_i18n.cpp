#include "ui/i18n.hpp"
#include "ui/typeface.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>

using namespace battle;
namespace {
void check(bool ok, const std::string& what) {
  if (!ok)
    throw std::runtime_error(what);
}
void same(std::string_view got, std::string_view wanted) {
  check(got == wanted, "Expected \"" + std::string(wanted) + "\" and got \"" + std::string(got) + "\"");
}

void characters() {
  const std::string sample = "A\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x9B\xA1";  // A, é, 中, 🛡
  size_t pos = 0;
  for (const char32_t wanted : {0x41u, 0xE9u, 0x4E2Du, 0x1F6E1u})
    check(i18n::decodeUtf8(sample, pos) == wanted, "A character was read wrongly");
  check(pos == sample.size(), "Reading stopped in front of the end");
  // A bad byte, a lone second one, one that is too long, half of a pair, and one cut short.
  for (const std::string bad : {"\xFFZ", "\x80Z", "\xC0Z", "\xE0Z", "\xF8Z"}) {
    pos = 0;
    check(i18n::decodeUtf8(bad, pos) == '?' && i18n::decodeUtf8(bad, pos) == 'Z', "Damaged text was not skipped");
  }
  for (const std::string bad : {"\xC1\x81", "\xE0\x80\x81", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xE4\xB8"}) {
    pos = 0;
    check(i18n::decodeUtf8(bad, pos) == '?' && pos == 1, "A forbidden character was accepted");
  }
  std::string text = "城镇A中";
  for (const auto* rest : {"城镇A", "城镇", "城", "", ""}) {
    i18n::popUtf8(text);
    same(text, rest);
  }
}

struct Folder {
  std::filesystem::path path = std::filesystem::temp_directory_path() / "hearth-levy-test-i18n";
  Folder() {
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
  }
  ~Folder() {
    std::error_code error;
    std::filesystem::remove_all(path, error);
  }
  void write(const char* name, std::string_view text) const { std::ofstream(path / name, std::ios::binary) << text; }
};

void catalogue() {
  const auto pack = i18n::parsePack("\xEF\xBB\xBF# remark\r\n@code = xx-YY\r\n@name = Test\r\nTwo\\nlines = Zwei\\nZeilen\r\n = nothing\nbroken\nA = B = C\n");
  check(pack.code == "xx-YY" && pack.name == "Test" && pack.entries.size() == 2, "A file was read wrongly");
  same(pack.entries[0].first, "Two\nlines");
  same(pack.entries[0].second, "Zwei\nZeilen");
  same(pack.entries[1].second, "B = C");

  const Folder folder;
  folder.write("de.lang", R"(@code = de
@name = Deutsch
Town = Stadt
wood = Holz
stone = Stein
coins = Münzen
Smith = Schmied
Rome = Rom
Town needs {} {} = Der Stadt fehlt {1}, und zwar {0}
Town needs {} = Der Stadt fehlt {}
{} and {} = {} und {}
Requires {}. = Verlangt {}.
{:.1f}s on site = {:.1f} s vor Ort
{}s = {} s
{} joined the lobby. = {} ist da.
Open   [T] = Öffnen   [T]
Bad {} = {} {} zu viel
Home = Haus
Usually {} = Sonst {!}
{} now uses {}. = {!1} steht jetzt für {0}.
{} rival = Gegner: {}
{:d} rival = {:d} Gegner
Click   Cut = Klick   Schlag
Run     {}     {} = Lauf     {}     {}
Fine = Fein
Fine @ Town leader = Geldstrafe
)");
  folder.write("de.more.lang", "@code = de\nTown = Dorf\nHall = Halle\n");
  folder.write("pt.lang", "@code = pt-BR\n@name = Português\nTown = Cidade\n");
  folder.write("broken.lang", "Town = no code\n");
  i18n::open(folder.path);
  check(i18n::available().size() == 3 && i18n::available()[1].name == "Deutsch", "The languages are wrong");
  same(i18n::code(), "en");
  same(i18n::tr("Town"), "Town");
  for (const auto& [tag, code] : std::map<std::string, std::string>{{"de", "de"}, {"de_AT.UTF-8", "de"}, {"DE-ch", "de"}, {"pt-PT", "pt-BR"},
                                                                    {"en-GB", "en"}, {"C.UTF-8", "en"}, {"", "en"}, {"ja", "en"}}) {
    i18n::select(tag);
    same(i18n::code(), code);
  }
  check(!i18n::select("ja") && i18n::select("en_US.UTF-8") && i18n::select("de"), "Unknown languages have to be reported");

  same(i18n::tr("Town"), "Stadt");  // the first file decides
  same(i18n::tr("Hall"), "Halle");
  same(i18n::tr("Not in there"), "Not in there");
  same(i18n::tr("Town needs 12 wood"), "Der Stadt fehlt Holz, und zwar 12");
  same(i18n::tr("Town needs 3 / 12 wood"), "Der Stadt fehlt Holz, und zwar 3 / 12");
  same(i18n::tr("Town needs stone"), "Der Stadt fehlt Stein");
  same(i18n::tr("Requires 12 wood and 3 stone."), "Verlangt 12 Holz und 3 Stein.");
  same(i18n::tr("2.5s on site"), "2.5 s vor Ort");
  same(i18n::tr("wood on site"), "wood on site");
  same(i18n::tr("12s"), "12 s");
  same(i18n::tr("Stones"), "Stones");
  same(i18n::tr("40 coins   /   Town    3"), "40 Münzen   /   Stadt    3");
  same(i18n::tr("Open   [T]"), "Öffnen   [T]");
  same(i18n::tr("Town needs a rest that nobody wrote down."), "Town needs a rest that nobody wrote down.");
  same(i18n::tr("Bad wood"), "Bad wood");  // the translation has a gap too many
  // Names stay, also when a player is called like a word of the game.
  same(i18n::tr("Anna joined the lobby."), "Anna ist da.");
  same(i18n::tr("Smith joined the lobby."), "Schmied ist da.");
  i18n::keep(std::vector<std::string>{"Smith", "x"});
  same(i18n::tr("Smith joined the lobby."), "Smith ist da.");
  same(i18n::tr("x joined the lobby."), "x ist da.");
  same(i18n::tr("Smith"), "Smith");
  same(i18n::tr("Smith   /   Town"), "Smith   /   Stadt");
  i18n::keep({});
  same(i18n::tr("Smith"), "Schmied");
  // The name of a key stays too, even one that means something else.
  same(i18n::tr("Usually Home"), "Sonst Home");
  same(i18n::tr("Town now uses Home."), "Home steht jetzt für Stadt.");
  same(i18n::tr("1 rival"), "1 Gegner");
  same(i18n::tr("Rome rival"), "Gegner: Rom");
  same(i18n::tr("Run     Click   Cut     Town"), "Lauf     Klick   Schlag     Stadt");
  // One word can mean two things.
  same(i18n::tr("Fine"), "Fein");
  i18n::place("Town leader");
  same(i18n::tr("Fine"), "Geldstrafe");
  same(i18n::tr("Town"), "Stadt");
  same(i18n::tr("Fine   /   Town"), "Fein   /   Stadt");
  i18n::place("Clothing");
  same(i18n::tr("Fine"), "Fein");
  i18n::place({});
  i18n::watch();
  i18n::tr("Something new   /   Town   /   12   /   [Home]   NE");
  i18n::tr("Town needs 12 Zinc");
  i18n::tr("Zebra Town");
  check(i18n::missing() == std::vector<std::string>{"Something new", "Zebra Town", "Zinc"}, "A missing text was not noticed");
  // What is already translated passes through.
  same(i18n::tr("木材 wood"), "木材 wood");
  same(i18n::tr("木材   /   12 wood"), "木材   /   12 Holz");
}

// The numbers of the gaps, and the keys in square brackets.
std::multiset<std::string> marks(std::string_view text, char open, char close) {
  std::multiset<std::string> result;
  int next = 0;
  for (size_t at = 0; (at = text.find(open, at)) != text.npos;) {
    const size_t end = text.find(close, at);
    check(end != text.npos, "A bracket stays open in: " + std::string(text));
    auto inside = std::string(text.substr(at + 1, end - at - 1));
    if (open == '{') {
      inside.erase(0, inside.starts_with('!'));
      inside = inside.empty() || inside[0] == ':' ? std::to_string(next++) : inside.substr(0, 1);
    }
    result.insert(inside);
    at = end + 1;
  }
  return result;
}

void shipped(const std::filesystem::path& art) {
  std::map<std::string, std::map<std::string, std::string>> found;
  std::vector<std::pair<std::string, std::string>> placed;  // with the language
  std::set<char32_t> used;
  int texts = 0;
  for (const auto& entry : std::filesystem::directory_iterator(art / "lang")) {
    std::ifstream in(entry.path(), std::ios::binary);
    const std::string content{std::istreambuf_iterator<char>(in), {}};
    const auto pack = i18n::parsePack(content);
    const auto file = entry.path().filename().string();
    check(!pack.code.empty() && !pack.name.empty(), file + " lacks @code or @name");
    for (const auto& [key, value] : pack.entries) {
      const auto [before, fresh] = found[pack.code].try_emplace(key, file);
      check(fresh, "Twice in " + before->second + " and " + file + ": " + key);
      check(!value.empty() && marks(key, '{', '}') == marks(value, '{', '}'), "The gaps differ in " + file + ": " + key);
      check(marks(key, '[', ']') == marks(value, '[', ']'), "The keys differ in " + file + ": " + key);
      if (key.contains(" @ "))
        placed.emplace_back(pack.code, key);
      for (size_t pos = 0; pos < value.size();)
        used.insert(i18n::decodeUtf8(value, pos));
      ++texts;
    }
  }
  check(texts > 0, "No translation was found");
  for (const auto& [code, key] : placed) {
    const auto at = key.find(" @ ");
    check(found[code].contains(key.substr(0, at)) && found[code].contains(key.substr(at + 3)) && !key.contains('{'),
          "Neither the text nor the heading may be unknown in: " + key);
  }
  // Each font of the interface has a companion for the characters it lacks.
  std::string lacking;
  for (const auto& [own, companion] : {std::pair{"SourceSansPro-Regular.ttf", "NotoSansSC-Regular.ttf"},
                                       {"SourceSansPro-SemiBold.ttf", "NotoSansSC-SemiBold.ttf"},
                                       {"NotoSerif-Regular.ttf", "NotoSerifSC-Medium.ttf"}}) {
    const Typeface latin(art / "fonts" / own), wide(art / "fonts" / companion);
    for (const char32_t c : used) {
      const auto& type = c < 0x2e80 ? latin : wide;
      const int glyph = type.glyph(c);
      if (c != ' ' && (!glyph || (type.outline(glyph, 16).empty() && c != 0x3000)))
        lacking += std::string(c < 0x2e80 ? own : companion) + " lacks U+" + [c] {
          char code[9];
          std::snprintf(code, sizeof(code), "%04X", unsigned(c));
          return std::string(code);
        }() + "\n";
    }
  }
  check(lacking.empty(), lacking + "Run game/tools/cut_fonts.py again");
  std::printf("%d texts, %zu characters\n", texts, used.size());
}

// A host can send any line of up to 100 characters, even one that nearly fits
// a hundred patterns in countless ways.
void hostile(const std::filesystem::path& art) {
  i18n::open(art / "lang");
  const auto start = std::chrono::steady_clock::now();
  for (const auto& language : i18n::available()) {
    i18n::select(language.code);
    for (const std::string_view bit : {"A ", "1 ", "of ", "Wood ", "wood, ", "A / ", "  A", "[E] "}) {
      std::string line;
      while (line.size() + bit.size() <= 100)
        line += bit;
      i18n::tr(line);
    }
  }
  check(std::chrono::steady_clock::now() - start < std::chrono::seconds(10), "A line from another computer can hold up the game");
}
}  // namespace

int main(int argc, char** argv) {
  try {
    check(argc == 2, "Usage: test_i18n <art folder>");
    characters();
    catalogue();
    shipped(argv[1]);
    hostile(argv[1]);
    std::puts("Characters, languages, patterns, names and the shipped translations hold");
    return 0;
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
  }
}
