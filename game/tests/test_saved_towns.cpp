#include "play/saved_towns.hpp"
#include "rts/session.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <format>
#include <fstream>
#include <stdexcept>

using namespace battle::rts;
namespace fs = std::filesystem;

namespace {
void check(bool ok, const char* why) {
  if (!ok)
    throw std::runtime_error(why);
}
struct Folder {
  fs::path path = fs::temp_directory_path() /
                  ("hearth-towns-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  ~Folder() {
    std::error_code error;
    fs::remove_all(path, error);
  }
};
void age(const fs::path& file, int minutes) {
  fs::last_write_time(file, fs::file_time_type::clock::now() - std::chrono::minutes(minutes));
}
}  // namespace

int main() try {
  const Folder folder;
  SavedTowns towns;
  check(!towns.ready() && towns.list().empty(), "a folder nobody named");
  towns.open(folder.path);
  check(towns.ready() && towns.list().empty(), "a folder that is not there yet");

  Session town;
  town.settings.slots[0].name = "Player";
  town.settings.slots[0].faction = Faction::Greek;
  check(town.start(), "cannot start");
  for (int i = 0; i < tickRate; ++i)
    town.update(1. / tickRate);

  const auto first = towns.fresh();
  check(town.save(first) && fs::exists(first), "first save");
  const auto second = towns.fresh();
  check(second != first && town.save(second), "a second save within the same second");
  age(first, 90);
  towns.refresh();
  check(towns.list().size() == 2 && towns.list()[0].file == second && towns.list()[1].file == first, "newest first");
  const auto& shown = towns.list()[0];
  check(shown.tick == tickRate && !shown.hosted && !shown.automatic && shown.settings.slots[0].faction == Faction::Greek,
        "wrong particulars");
  check(shown.title() == "Plains, day 1" && shown.about() == "Greek   /   1 rival", "wrong description");
  check(shown.when().starts_with("Today") || shown.when().starts_with("Yesterday"), "wrong time");

  // Three automatic saves take turns, the oldest first.
  fs::path mine[3];
  for (int i = 0; i < 3; ++i) {
    mine[i] = towns.automatic();
    check(!fs::exists(mine[i]) && town.save(mine[i]), "a free automatic save");
    age(mine[i], 30 - 10 * i);
  }
  check(towns.automatic() == mine[0], "the oldest automatic save goes first");
  age(mine[0], 1);
  check(towns.automatic() == mine[1], "then the next one");
  towns.refresh();
  check(towns.list().size() == 5 && std::ranges::count(towns.list(), true, &SavedTown::automatic) == 3, "both kinds");

  // Files of other versions, broken ones and strangers stay where they are.
  const auto stale = folder.path / "town-20250101-120000.v26.town", broken = folder.path / std::format("odd.v{}.town", wire::protocol & 255),
             other = folder.path / "notes.txt";
  for (const auto& file : {stale, broken, other})
    std::ofstream(file, std::ios::binary) << "Not a town.";
  towns.refresh();
  check(towns.list().size() == 5, "listed something that is not a town");
  check(!towns.remove(other) && fs::exists(other), "deleted a file that is not listed");
  check(towns.remove(first) && !fs::exists(first) && towns.list().size() == 4, "delete one town");
  check(fs::exists(stale) && fs::exists(broken), "touched other files");
  std::puts("Saved towns are listed, take turns and can be deleted one by one.");
} catch (const std::exception& e) {
  std::fprintf(stderr, "Saved towns failed: %s\n", e.what());
  return 1;
}
