#include "ui/i18n.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_set>

namespace {

void check(bool ok, const char* msg) {
  if (!ok) throw std::runtime_error(msg);
}

int countPlaceholders(std::string_view s) {
  int count = 0;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '{') {
      if (i + 1 < s.size() && s[i + 1] == '{') {
        ++i;
        continue;
      }
      const size_t close = s.find('}', i + 1);
      check(close != std::string_view::npos, "unclosed format placeholder in translation");
      ++count;
      i = close;
    } else if (s[i] == '}') {
      if (i + 1 < s.size() && s[i + 1] == '}') {
        ++i;
        continue;
      }
      check(false, "unmatched closing brace in translation");
    }
  }
  return count;
}

void testUtf8() {
  using namespace battle::i18n;
  const std::string sample = "A\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x9B\xA1";  // A, é, 中, 🛡
  size_t pos = 0;
  check(decodeUtf8(sample, pos) == 'A', "ASCII decode");
  check(decodeUtf8(sample, pos) == 0xE9, "2-byte UTF-8 decode");
  check(decodeUtf8(sample, pos) == 0x4E2D, "3-byte UTF-8 decode");
  check(decodeUtf8(sample, pos) == 0x1F6E1, "4-byte UTF-8 decode");
  check(pos == sample.size(), "UTF-8 end position");

  // Malformed bytes safely fall back to '?'.
  const std::string bad = "\xFF\x80Z";
  pos = 0;
  check(decodeUtf8(bad, pos) == '?', "invalid lead byte");
  check(decodeUtf8(bad, pos) == '?', "stray continuation byte");
  check(decodeUtf8(bad, pos) == 'Z', "recovery after invalid bytes");

  // popUtf8 pops whole code points.
  std::string cut = "城镇A中";
  popUtf8(cut);
  check(cut == "城镇A", "pop 3-byte CJK");
  popUtf8(cut);
  check(cut == "城镇", "pop ASCII");
  popUtf8(cut);
  check(cut == "城", "pop second CJK");
}

void testParsingAndFallback(const std::filesystem::path& langDir) {
  using namespace battle::i18n;
  auto parsed = parsePack("\xEF\xBB\xBF# comment\n@code = xx-YY\n@name = Test\nHello = 你好\nDay {} = 第 {} 天\n");
  check(parsed.code == "xx-YY" && parsed.name == "Test", "pack metadata");
  check(parsed.entries.size() == 2 && parsed.entries[0].first == "Hello" && parsed.entries[0].second == "你好",
        "pack entries");

  // Force English (--smoke) ignores system locale and keeps pass-through.
  init(langDir, "zh-CN", true);
  check(code() == "en", "forceEnglish pins to en");
  check(tr("Town") == "Town", "en pass-through");

  // Select Simplified Chinese via exact tag and Apple/BCP47 script tag.
  init(langDir, "zh-Hans-CN", false);
  check(code() == "zh-CN", "zh-Hans-CN resolves to zh-CN");
  check(languageName() == "简体中文", "zh-CN display name");
  check(tr("Town") != "Town", "zh-CN translates Town");
  check(tr("Untranslated sentinel string 12345") == "Untranslated sentinel string 12345",
        "missing key falls back to English");
  check(trf("DAY {}", 3) != "DAY 3", "trf formats translated template");

  // Format safety: broken translation template never throws.
  auto tmp = std::filesystem::temp_directory_path() / "hl_test_i18n_bad";
  std::filesystem::create_directories(tmp);
  {
    std::ofstream out(tmp / "zz.lang", std::ios::binary);
    out << "@code = zz\n@name = Broken\nCount {} = Broken {0} {1}\n";
  }
  init(tmp, "zz", false);
  check(trf("Count {}", 7) == "Count 7", "broken format falls back to English");
  std::filesystem::remove_all(tmp);

  // Validate every shipped .lang pack in langDir for duplicate keys and format placeholder parity.
  int packsChecked = 0;
  for (const auto& entry : std::filesystem::directory_iterator(langDir)) {
    if (!entry.is_regular_file() || entry.path().extension() != ".lang") continue;
    std::ifstream in(entry.path(), std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto pack = parsePack(content);
    check(!pack.code.empty() && !pack.name.empty(), "shipped pack missing @code or @name");
    std::unordered_set<std::string> seen;
    for (const auto& [k, v] : pack.entries) {
      if (!seen.insert(k).second)
        throw std::runtime_error("Duplicate i18n key in " + entry.path().filename().string() + ": " + k);
      check(!v.empty(), "empty translation value");
      if (countPlaceholders(k) != countPlaceholders(v))
        throw std::runtime_error("Placeholder count mismatch for key: " + k);
    }
    ++packsChecked;
  }
  check(packsChecked >= 1, "expected at least one shipped language pack");
  reset();
}

}  // namespace

int main(int argc, char** argv) {
  try {
    check(argc >= 2, "usage: test_i18n <lang_dir>");
    testUtf8();
    testParsingAndFallback(argv[1]);
    std::puts("i18n UTF-8, locale resolution, formatting and pack validation passed");
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "i18n test failed: %s\n", e.what());
    return 1;
  }
}
