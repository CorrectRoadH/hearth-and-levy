#include "log.hpp"
#include <chrono>
#include <fstream>
#include <mutex>

namespace battle::platform {
namespace {
std::mutex guard;  // the engine reports from its own threads
std::ofstream file;
std::chrono::steady_clock::time_point begun;
}  // namespace

void beginLog(const std::filesystem::path& folder) {
  const std::lock_guard lock(guard);
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  std::filesystem::rename(folder / "log.txt", folder / "log-previous.txt", error);
  file.open(folder / "log.txt", std::ios::trunc);
  begun = std::chrono::steady_clock::now();
}
void note(std::string_view line) {
  const std::lock_guard lock(guard);
  if (!file.is_open())
    return;
  const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begun).count();
  file << time / 1000 << '.' << char('0' + time / 100 % 10) << " s  " << line << std::endl;
}
}  // namespace battle::platform
