#pragma once
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace battle::i18n {
// Finds the pattern behind a finished text. "Town needs 12 wood" comes from
// "Town needs {} {}" and takes its translation, with each part put in place.
// A translation can change the order with {1} and {0}, and {!} leaves a part
// as it is, such as the name of a key.
class Phrases {
 public:
  // Translates what stands in a gap, or refuses it.
  using Part = std::function<std::optional<std::string>(std::string_view)>;
  void add(std::string_view english, std::string_view translation);
  // The most specific pattern comes first. Call it after the last `add`.
  void arrange();
  void clear() { list.clear(); }
  // Gives up when no effort is left. The texts of the game need little, but
  // one that comes from another computer could be made to take minutes.
  static constexpr int patience = 20000;
  std::optional<std::string> find(std::string_view text, const Part& part, int& effort) const;

 private:
  struct Phrase {
    std::vector<std::string> pieces;  // before, between and after the gaps
    std::vector<bool> numbers;        // gaps such as {:.1f} and {}s, for numbers only
    std::vector<bool> plain;          // gaps that nobody translates
    std::vector<std::pair<std::string, int>> result;  // text and the gap after it, or -1
    size_t letters = 0;
  };
  std::vector<Phrase> list;
  static bool match(const Phrase&, size_t gap, std::string_view rest, std::vector<std::string>& parts, const Part&, int& effort);
};
// Digits with their signs, such as "12", "-3.5", "40%" or "3 / 12".
bool number(std::string_view text);
}  // namespace battle::i18n
