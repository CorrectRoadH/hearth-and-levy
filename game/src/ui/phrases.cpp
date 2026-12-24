#include "phrases.hpp"
#include <algorithm>
#include <cctype>
#include <span>

namespace battle::i18n {
bool number(std::string_view text) {
  if (const auto of = text.find(" / "); of != text.npos)
    return number(text.substr(0, of)) && number(text.substr(of + 3));
  return std::ranges::any_of(text, [](unsigned char c) { return std::isdigit(c); }) &&
         text.find_first_not_of("0123456789.,:+-%") == text.npos;
}
namespace {
// Calls back with the text in front of each gap and what stands between its
// braces, then with the rest.
template <typename Gap>
std::string_view gaps(std::string_view pattern, Gap&& gap) {
  for (size_t open; (open = pattern.find('{')) != pattern.npos;) {
    const size_t close = pattern.find('}', open);
    if (close == pattern.npos)
      break;
    gap(pattern.substr(0, open), pattern.substr(open + 1, close - open - 1));
    pattern.remove_prefix(close + 1);
  }
  return pattern;
}
// Whether the pieces after a gap can still follow each other in this rest.
bool follow(std::span<const std::string> pieces, std::string_view rest) {
  for (; pieces.size() > 1; pieces = pieces.subspan(1)) {
    const size_t at = rest.find(pieces.front(), 1);
    if (at == rest.npos)
      return false;
    rest.remove_prefix(at + pieces.front().size());
  }
  return rest.size() > pieces.front().size() && rest.ends_with(pieces.front());
}
}  // namespace

void Phrases::add(std::string_view english, std::string_view translation) {
  Phrase phrase;
  const auto last = gaps(english, [&](std::string_view before, std::string_view format) {
    phrase.pieces.emplace_back(before);
    phrase.numbers.push_back(format.find(':') != format.npos);
  });
  if (phrase.pieces.empty())
    return;
  phrase.pieces.emplace_back(last);
  // "{}s" means seconds and not the plural of every word.
  const auto letter = [](unsigned char c) { return std::isalpha(c) != 0; };
  for (size_t i = 0; i < phrase.numbers.size(); ++i) {
    const auto &before = phrase.pieces[i], &after = phrase.pieces[i + 1];
    if ((!before.empty() && letter(before.back())) || (!after.empty() && letter(after.front())))
      phrase.numbers[i] = true;
  }
  phrase.plain.resize(phrase.numbers.size());
  int next = 0;
  bool complete = true;
  const auto rest = gaps(translation, [&](std::string_view before, std::string_view format) {
    const bool plain = format.starts_with('!');
    format.remove_prefix(plain);
    const bool chosen = !format.empty() && std::isdigit(static_cast<unsigned char>(format[0]));
    const int gap = chosen ? format[0] - '0' : next++;
    phrase.result.emplace_back(before, gap);
    if (gap >= int(phrase.plain.size()))
      complete = false;
    else if (plain)
      phrase.plain[size_t(gap)] = true;
  });
  phrase.result.emplace_back(rest, -1);
  // A gap that the pattern lacks would have nothing to show.
  if (!complete)
    return;
  for (const auto& piece : phrase.pieces)
    phrase.letters += piece.size();
  list.push_back(std::move(phrase));
}
void Phrases::arrange() {
  const auto strict = [](const Phrase& phrase) { return std::ranges::count(phrase.numbers, true); };
  std::ranges::stable_sort(list, [&](const Phrase& a, const Phrase& b) {
    if (a.letters != b.letters)
      return a.letters > b.letters;
    return a.numbers.size() != b.numbers.size() ? a.numbers.size() < b.numbers.size() : strict(a) > strict(b);
  });
}
bool Phrases::match(const Phrase& phrase, size_t gap, std::string_view rest, std::vector<std::string>& parts, const Part& part,
                    int& effort) {
  const auto& next = phrase.pieces[gap + 1];
  const auto fits = [&](std::string_view inside) {
    if (inside.empty() || (phrase.numbers[gap] && !number(inside)))
      return false;
    auto word = phrase.plain[gap] ? std::optional(std::string(inside)) : part(inside);
    if (word)
      parts.push_back(std::move(*word));
    return word.has_value();
  };
  if (gap + 1 == phrase.numbers.size())
    return rest.size() > next.size() && rest.ends_with(next) && fits(rest.substr(0, rest.size() - next.size()));
  for (size_t at = rest.find(next, 1); at != rest.npos; at = rest.find(next, at + 1)) {
    const auto after = rest.substr(at + next.size());
    if (--effort < 0 || !follow(std::span(phrase.pieces).subspan(gap + 2), after))
      return false;  // a later place would leave even less
    if (!fits(rest.substr(0, at)))
      continue;
    if (match(phrase, gap + 1, after, parts, part, effort))
      return true;
    parts.pop_back();
  }
  return false;
}
std::optional<std::string> Phrases::find(std::string_view text, const Part& part, int& effort) const {
  std::vector<std::string> parts;
  effort -= int(list.size() / 32);  // for the way through all of them
  for (const auto& phrase : list) {
    const auto& first = phrase.pieces.front();
    if (text.size() <= phrase.letters || !text.starts_with(first) || !text.ends_with(phrase.pieces.back()))
      continue;
    if (--effort < 0)
      return {};
    parts.clear();
    if (!match(phrase, 0, text.substr(first.size()), parts, part, effort))
      continue;
    std::string result;
    for (const auto& [before, gap] : phrase.result) {
      result += before;
      if (gap >= 0)
        result += parts[size_t(gap)];
    }
    return result;
  }
  return {};
}
}  // namespace battle::i18n
