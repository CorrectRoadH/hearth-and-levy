#include "saved_towns.hpp"
#include "rts/save_file.hpp"
#include "town/community.hpp"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>

namespace battle::rts {
namespace {
constexpr std::string_view ending = ".town", own = "autosave";
constexpr int kept = 3;

std::string suffix() { return std::format(".v{}{}", wire::protocol & 255, ending); }

std::tm calendar(std::filesystem::file_time_type time) {
  const auto seconds = std::chrono::system_clock::to_time_t(
      std::chrono::time_point_cast<std::chrono::system_clock::duration>(std::chrono::clock_cast<std::chrono::system_clock>(time)));
  std::tm result{};
#ifdef _WIN32
  localtime_s(&result, &seconds);
#else
  localtime_r(&seconds, &result);
#endif
  return result;
}
// Reads no further than the terms of the match and its clock.
std::optional<SavedTown> glance(const std::filesystem::path& path) try {
  std::ifstream in(path, std::ios::binary);
  wire::Bytes head(1024);
  in.read(reinterpret_cast<char*>(head.data()), std::streamsize(head.size()));
  head.resize(size_t(in.gcount()));
  wire::Reader file(head);
  if (file.type != wire::Message::TownSave)
    return {};
  SavedTown town;
  town.hosted = file.byte() != 0;
  town.gone = file.byte();
  town.settings = file.settings();
  town.tick = int(file.integer());
  if (!town.settings.valid() || town.tick < 0 || town.tick > saves::maxTicks)
    return {};
  town.file = path;
  town.time = std::filesystem::last_write_time(path);
  town.automatic = path.filename().string().starts_with(own);
  return town;
} catch (...) {
  return {};
}
}  // namespace

std::string SavedTown::title() const {
  return std::format("{}, day {}", settings.muster ? "Muster" : name(settings.map), 1 + tick / Community::day);
}
std::string SavedTown::about() const {
  const auto& seat = settings.slots[0];
  const int others = settings.count() - 1;
  return std::format("{}{}   /   {} {}{}", name(seat.faction), seat.hero ? " hero" : "", others, others == 1 ? "rival" : "rivals",
                     hosted ? "   /   Shared match" : "");
}
std::string SavedTown::when() const {
  const auto then = calendar(time), now = calendar(std::filesystem::file_time_type::clock::now()),
             before = calendar(std::filesystem::file_time_type::clock::now() - std::chrono::hours(24));
  const auto same = [&](const std::tm& day) { return day.tm_year == then.tm_year && day.tm_yday == then.tm_yday; };
  const auto clock = std::format("{:02}:{:02}", then.tm_hour, then.tm_min);
  if (same(now))
    return "Today, " + clock;
  if (same(before))
    return "Yesterday, " + clock;
  constexpr std::string_view months[]{"January", "February", "March",     "April",   "May",      "June",
                                      "July",    "August",   "September", "October", "November", "December"};
  return std::format("{} {} {}, {}", then.tm_mday, months[then.tm_mon], 1900 + then.tm_year, clock);
}

void SavedTowns::open(std::filesystem::path place) {
  folder = std::move(place);
  refresh();
}
void SavedTowns::refresh() {
  towns.clear();
  std::error_code error;
  if (folder.empty())
    return;
  for (const auto& entry : std::filesystem::directory_iterator(folder, error))
    if (entry.is_regular_file(error) && entry.path().filename().string().ends_with(suffix()))
      if (auto town = glance(entry.path()))
        towns.push_back(std::move(*town));
  std::ranges::sort(towns, std::greater{}, &SavedTown::time);
}
std::filesystem::path SavedTowns::fresh() const {
  const auto now = calendar(std::filesystem::file_time_type::clock::now());
  const auto stem = std::format("town-{:04}{:02}{:02}-{:02}{:02}{:02}", 1900 + now.tm_year, now.tm_mon + 1, now.tm_mday, now.tm_hour,
                                now.tm_min, now.tm_sec);
  auto file = folder / (stem + suffix());
  std::error_code error;
  for (int again = 2; std::filesystem::exists(file, error) && again < 100; ++again)
    file = folder / std::format("{}-{}{}", stem, again, suffix());
  return file;
}
std::filesystem::path SavedTowns::automatic() const {
  std::filesystem::path oldest;
  std::filesystem::file_time_type time{};
  for (int i = 1; i <= kept; ++i) {
    const auto file = folder / std::format("{}-{}{}", own, i, suffix());
    std::error_code error;
    const auto written = std::filesystem::last_write_time(file, error);
    if (error)
      return file;
    if (oldest.empty() || written < time) {
      oldest = file;
      time = written;
    }
  }
  return oldest;
}
bool SavedTowns::remove(const std::filesystem::path& file) {
  // Only what this list shows can be deleted from it.
  if (std::ranges::find(towns, file, &SavedTown::file) == towns.end())
    return false;
  std::error_code error;
  const bool gone = std::filesystem::remove(file, error);
  refresh();
  return gone && !error;
}
}  // namespace battle::rts
