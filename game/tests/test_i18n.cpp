#include "ui/i18n.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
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
  folder.write("de.lang", "@code = de\n@name = Deutsch\nTown = Stadt\nwood = Holz\n");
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
}

}  // namespace

int main(int argc, char** argv) {
  try {
    check(argc == 2, "Usage: test_i18n <art folder>");
    characters();
    catalogue();
    // The shipped files, too.
    i18n::open(std::filesystem::path(argv[1]) / "lang");
    check(i18n::select("zh-Hans") && i18n::tr("Hearth") == "Hearth" && i18n::tr("Town") != "Town", "The Chinese texts are missing");
    std::puts("Characters, languages and texts hold");
    return 0;
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
  }
}
