#include "assets.hpp"
#include <windows.h>
#include <compressapi.h>
#include <atomic>
#include <cmath>
#include <span>
#include <fstream>
#include <stdexcept>
#include <cstring>
namespace battle {
namespace {
struct Header{char magic[8];uint32_t raw,compressed;};
struct Material {float albedo[3],metal,roughness;iso_finish finish;};
struct PackedVertex {float pos[3];int16_t n[3];uint16_t material;};
struct Part {char key[24];uint32_t vertices,indices;};
static_assert(sizeof(PackedVertex)==20&&sizeof(Material)==24&&sizeof(Part)==32);

std::atomic<uint64_t> nextId{100};
}
Assets::Assets(const std::filesystem::path& directory,std::initializer_list<const char*> packs):
 mesh(armourMesh(44)),revision(nextId++){
  for(auto stem:packs)load(directory/(std::string(stem)+".pack"));
}
void Assets::load(const std::filesystem::path& file){
  auto ensure=[&](bool ok){if(!ok)throw std::runtime_error("Invalid asset pack "+file.string());};
  std::ifstream stream(file,std::ios::binary|std::ios::ate);
  if(!stream)throw std::runtime_error("Missing asset pack "+file.string());
  const std::streamoff length=stream.tellg();
  stream.seekg(0);
  Header header{};
  ensure(bool(stream.read(reinterpret_cast<char*>(&header),sizeof(header))));
  constexpr uint32_t limit=128u<<20;
  ensure(!std::memcmp(header.magic,"ISOPACK3",8) && header.raw && header.raw<=limit &&
    header.compressed && header.compressed<=limit && length==std::streamoff(sizeof(Header)+header.compressed));
  std::vector<char> compressed(header.compressed),content(header.raw);
  ensure(bool(stream.read(compressed.data(),header.compressed)));
  DECOMPRESSOR_HANDLE decoder{};
  ensure(CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&decoder)!=0);
  size_t written=0;
  bool ok=Decompress(decoder,compressed.data(),compressed.size(),content.data(),content.size(),&written)!=0;
  CloseDecompressor(decoder);
  ensure(ok&&written==content.size());
  std::span<const char> bytes(content);
  auto read=[&](auto* out,size_t count=1){
    ensure(count<=bytes.size()/sizeof(*out));
    std::memcpy(out,bytes.data(),count*sizeof(*out));
    bytes=bytes.subspan(count*sizeof(*out));
  };
  uint32_t mats=0,num=0;read(&mats);read(&num);
  ensure(mats && mats<=1024 && num && num+parts.size()<=ISO_MESH_PARTS-ISO_CROWD_JOINTS);
  std::vector<Material> palette(mats);
  read(palette.data(),mats);
  for(auto& m:palette)ensure(m.finish<=ISO_SKIN && std::isfinite(m.roughness)&&std::isfinite(m.metal)&&std::isfinite(m.albedo[0]+m.albedo[1]+m.albedo[2]));
  std::vector<PackedVertex> input;
  for(uint32_t j=0;j<num;j++){
    Part part{};read(&part);
    ensure(part.key[0] && part.key[23]==0 && part.vertices && part.indices && part.indices%3==0);
    // Bound the shared resident geometry by its actual upload size. Every
    // person and building references this buffer, regardless of population.
    constexpr size_t vertexBudget=ISO_MESH_VERTEX_BYTES/sizeof(iso_crowd_vertex);
    if(mesh.vertices.size()+part.vertices>vertexBudget || mesh.indices.size()+part.indices>0xffffff)
      throw std::runtime_error("Asset budget exceeded by "+std::string(part.key)+" ("+
        std::to_string(mesh.vertices.size()+part.vertices)+" vertices, "+
        std::to_string(mesh.indices.size()+part.indices)+" indices)");
    uint32_t index=ISO_CROWD_JOINTS+uint32_t(parts.size());
    ensure(parts.emplace(part.key,index).second);
    input.resize(part.vertices);read(input.data(),input.size());
    uint32_t base=uint32_t(mesh.vertices.size());
    // One glass shell per lantern. Group its co-located vertices once,
    // when loading the pack, so runtime placement needs only a transform.
    struct Shell {V sum;int count=0;};
    std::vector<Shell> glass;
    for(auto& v:input){
      ensure(v.material<mats);
      auto& mat=palette[v.material];
      for(float coord:v.pos)ensure(std::isfinite(coord)&&std::abs(coord)<128);
      if(mat.finish==ISO_LAMP_GLASS){
        V vertex{v.pos[0],v.pos[1],v.pos[2]};
        auto found=std::ranges::find_if(glass,[&](const Shell& shell){
          V d=vertex-shell.sum*(1.f/shell.count);
          return d.dot(d)<.32f*.32f;
        });
        auto& shell=found==glass.end()?glass.emplace_back():*found;
        shell.sum=shell.sum+vertex;
        ++shell.count;
      }
      mesh.vertices.push_back({{v.pos[0],v.pos[1],v.pos[2]},
          {v.n[0]/32767.f,v.n[1]/32767.f,v.n[2]/32767.f},
          {mat.albedo[0],mat.albedo[1],mat.albedo[2]},mat.metal,index,mat.roughness,mat.finish});
    }
    for(auto& shell:glass)lamps[index].push_back(shell.sum*(1.f/shell.count));
    size_t offset=mesh.indices.size();
    mesh.indices.resize(offset+part.indices);
    read(mesh.indices.data()+offset,part.indices);
    for(auto& i:std::span(mesh.indices).subspan(offset)){
      ensure(i<part.vertices);i+=base;
    }
  }

  ensure(bytes.empty());
}
std::string_view Assets::name(uint32_t id)const{
  for(const auto& [label,index]:parts)if(index==id)return label;
  throw std::out_of_range("Unknown asset index");
}
uint32_t Assets::id(std::string_view key)const{
  auto found=parts.find(key);
  if(found==parts.end())throw std::runtime_error("Missing model "+std::string(key));
  return found->second;
}

} // namespace battle
