#pragma once
#include "people/armour.hpp"
#include "people/body.hpp"
#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace battle {
// Immutable, shared mesh data. Resolve names once on load, then submit by index.
struct Assets {
  Assets(const std::filesystem::path& directory, std::initializer_list<const char*> packs);
  Mesh mesh;
  // Fixture centres in the same local frame as each baked mesh.
  std::array<std::vector<V>,ISO_MESH_PARTS> lamps;
  bool has(std::string_view key)const{return parts.contains(key);}
  uint32_t id(std::string_view key)const;
  std::string_view name(uint32_t id)const;
  uint64_t revision;
 private:
  std::map<std::string,uint32_t,std::less<>> parts;
  void load(const std::filesystem::path& file);
};
} // namespace battle
