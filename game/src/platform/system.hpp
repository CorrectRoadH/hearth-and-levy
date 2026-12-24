#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace battle::platform {
std::filesystem::path installDirectory();
// Settings, saves and logs. Empty when the account has no such folder.
std::filesystem::path userDirectory();
int processId();
// Leaves line endings alone in frames written to a pipe.
void binaryOutput();
// A windowed program still prints into the terminal that started it.
void joinConsole();
// Writes a report into the folder and tells the player before the end.
void catchCrashes(std::filesystem::path folder);
void alert(std::string_view title, std::string_view text);
bool reveal(const std::filesystem::path& folder);
std::string systemName();
// Of the account, such as "zh-CN" or "zh_CN.UTF-8". Empty if unknown.
std::string language();
// Waits far more exactly than the clock of a sleeping thread allows.
void rest(double seconds);
}  // namespace battle::platform
