// A file that is read as a whole and then walked through.
#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace game {

class File {
 public:
  explicit File(const std::filesystem::path& path) : bytes_(std::filesystem::file_size(path)) {
    std::ifstream(path, std::ios::binary).read(bytes_.data(), std::streamsize(bytes_.size()));
  }
  size_t size() const { return bytes_.size(); }
  template <typename T>
  const T* take(size_t count) {
    const char* start = bytes_.data() + at_;
    at_ += count * sizeof(T);
    if (at_ > bytes_.size()) throw std::runtime_error("A file is shorter than it says");
    return reinterpret_cast<const T*>(start);
  }
  template <typename T = uint32_t>
  T next() { return *take<T>(1); }
  // A length, then letters that are filled up to whole words.
  std::string text() {
    const uint32_t length = next();
    return {take<char>((length + 3) / 4 * 4), length};
  }

 private:
  std::vector<char> bytes_;
  size_t at_ = 0;
};

}  // namespace game
