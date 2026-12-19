#pragma once
#include "wire.hpp"
#include <filesystem>
#include <fstream>

namespace battle::rts::saves {
constexpr size_t maxFile = 48u * 1024 * 1024;
constexpr int maxTicks = tickRate * 3600 * 6;

inline wire::Bytes read(const std::filesystem::path &path) {
  const auto size = std::filesystem::file_size(path);
  if (size < 16 || size > maxFile)
    throw wire::Error{};
  wire::Bytes raw(size);
  std::ifstream in(path, std::ios::binary);
  if (!in.read(reinterpret_cast<char *>(raw.data()), std::streamsize(size)))
    throw wire::Error{};
  // The previous checkpoint used the same solo skirmish format. This
  // exception is local to files and never applies to network traffic.
  if ((raw[0] == 0x15 || raw[0] == 0x16) && raw[1] == 0x54 && raw[2] == 0x54 && raw[3] == 0x42 &&
      raw[4] == int(wire::Message::Save))
    raw[0] = uint8_t(wire::protocol & 0xffu);
  return raw;
}

inline void write(const std::filesystem::path &path, const wire::Bytes &bytes) {
  if (bytes.size() > maxFile)
    throw wire::Error{};
  if (path.has_parent_path())
    std::filesystem::create_directories(path.parent_path());
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
  out.close();
  if (!out)
    throw wire::Error{};
  std::filesystem::rename(temp, path);
}
} // namespace battle::rts::saves
