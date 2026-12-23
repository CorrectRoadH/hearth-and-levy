#pragma once
#include <filesystem>
#include <string_view>

namespace battle::platform {
// Keeps a short record of this start and of the one before, so that a player
// can look up or pass on what went wrong. Nothing is written until a folder
// is named.
void beginLog(const std::filesystem::path& folder);
void note(std::string_view line);
}  // namespace battle::platform
