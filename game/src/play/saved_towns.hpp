#pragma once
#include "rts/world.hpp"
#include <filesystem>
#include <optional>
#include <vector>

namespace battle::rts {
struct SavedTown {
  std::filesystem::path file;
  std::filesystem::file_time_type time{};
  Settings settings;
  int tick = 0;
  unsigned gone = 0;  // seats whose players left for good
  bool hosted = false, automatic = false;
  std::string title() const;  // "Frontier, day 14"
  std::string about() const;  // "Rome, 3 rivals"
  std::string when() const;   // "Today, 18:45"
};

// The towns kept in one folder, newest first. Those of other versions stay
// on the disk for the game that wrote them, but are not listed.
class SavedTowns {
 public:
  void open(std::filesystem::path place);
  void refresh();
  const std::vector<SavedTown>& list() const { return towns; }
  bool ready() const { return !folder.empty(); }
  // Each save that a player asks for gets a file of its own.
  std::filesystem::path fresh() const;
  // The game keeps three by itself and gives up the oldest.
  std::filesystem::path automatic() const;
  bool remove(const std::filesystem::path& file);

 private:
  std::filesystem::path folder;
  std::vector<SavedTown> towns;
};
}  // namespace battle::rts
