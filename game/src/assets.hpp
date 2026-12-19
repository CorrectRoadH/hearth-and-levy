#pragma once
#include "people/armour.hpp"
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace battle {
// Immutable, shared mesh data. Resolve names once on load, then submit by index.
struct Assets {
  Assets(const std::filesystem::path& directory, std::initializer_list<const char*> packs);
  Mesh mesh;
  bool has(std::string_view key)const{return parts.contains(key);}
  uint32_t id(std::string_view key)const;
  std::string_view name(uint32_t id)const;
  uint64_t revision;
 private:
  std::map<std::string,uint32_t,std::less<>> parts;
  void load(const std::filesystem::path& file);
};
} // namespace battle
