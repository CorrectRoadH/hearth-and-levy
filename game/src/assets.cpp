#include "assets.hpp"
#ifdef _WIN32
#include <windows.h>
#include <compressapi.h>
#endif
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

#ifndef _WIN32
bool decompressXpressHuff(std::span<const uint8_t> src, std::span<uint8_t> dst) {
  auto u16 = [](const uint8_t* p) -> uint16_t { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); };
  auto u32 = [](const uint8_t* p) -> uint32_t {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
  };
  auto u64 = [&](const uint8_t* p) -> uint64_t { return uint64_t(u32(p)) | (uint64_t(u32(p + 4)) << 32); };
  // Windows Compression API buffer-mode header (28 bytes) wrapping MS-XCA XPRESS Huffman blocks.
  if (src.size() < 28 || u32(src.data()) != 0xC0E5510Au || src[7] != 4) return false;
  const uint64_t totalRaw = u64(src.data() + 8);
  if (totalRaw != dst.size()) return false;
  size_t pos = 24;
  size_t outPos = 0;
  std::vector<uint16_t> table(32768);
  while (outPos < dst.size()) {
    if (pos + 4 > src.size()) return false;
    const uint32_t blockComp = u32(src.data() + pos);
    pos += 4;
    if (blockComp > src.size() - pos) return false;
    const size_t blockEnd = pos + blockComp;
    while (outPos < dst.size() && pos < blockEnd) {
      if (pos + 256 > blockEnd) return false;
      uint8_t lens[512];
      for (int i = 0; i < 256; ++i) {
        lens[2 * i] = src[pos + i] & 0xF;
        lens[2 * i + 1] = src[pos + i] >> 4;
      }
      pos += 256;
      size_t idx = 0;
      for (int bits = 1; bits <= 15; ++bits) {
        const size_t step = size_t(1) << (15 - bits);
        for (int sym = 0; sym < 512; ++sym) {
          if (lens[sym] == bits) {
            if (idx + step > 32768) return false;
            const uint16_t entry = uint16_t((sym << 4) | bits);
            for (size_t k = 0; k < step; ++k) table[idx + k] = entry;
            idx += step;
          }
        }
      }
      if (idx != 32768 || pos + 4 > blockEnd) return false;
      uint32_t bitsBuf = (uint32_t(u16(src.data() + pos)) << 16) | u16(src.data() + pos + 2);
      pos += 4;
      int bitsLeft = 16;
      const size_t chunkEnd = std::min(dst.size(), outPos + size_t(65536));
      for (;;) {
        const uint16_t entry = table[bitsBuf >> 17];
        uint32_t sym = entry >> 4;
        const int blen = entry & 0xF;
        bitsBuf <<= blen;
        bitsLeft -= blen;
        if (bitsLeft < 0) {
          uint16_t w = 0;
          if (pos + 2 <= blockEnd) w = u16(src.data() + pos);
          pos += 2;
          bitsBuf |= uint32_t(w) << (-bitsLeft);
          bitsLeft += 16;
        }
        if (sym < 256) {
          if (outPos >= dst.size()) return false;
          dst[outPos++] = uint8_t(sym);
        } else {
          if (sym == 256 && outPos == dst.size()) break;
          sym -= 256;
          uint32_t length = sym & 0xF;
          const uint32_t offBits = sym >> 4;
          if (length == 15) {
            if (pos >= blockEnd) return false;
            length = src[pos++];
            if (length == 255) {
              if (pos + 2 > blockEnd) return false;
              length = u16(src.data() + pos);
              pos += 2;
              if (length == 0) {
                if (pos + 4 > blockEnd) return false;
                length = u32(src.data() + pos);
                pos += 4;
              }
              if (length < 15) return false;
              length -= 15;
            }
            length += 15;
          }
          length += 3;
          uint32_t off = 1;
          if (offBits > 0) {
            off = (1u << offBits) + (bitsBuf >> (32 - offBits));
            bitsBuf <<= offBits;
            bitsLeft -= int(offBits);
            if (bitsLeft < 0) {
              uint16_t w = 0;
              if (pos + 2 <= blockEnd) w = u16(src.data() + pos);
              pos += 2;
              bitsBuf |= uint32_t(w) << (-bitsLeft);
              bitsLeft += 16;
            }
          }
          if (off > outPos || length > dst.size() - outPos) return false;
          size_t copyFrom = outPos - off;
          for (uint32_t k = 0; k < length; ++k) dst[outPos++] = dst[copyFrom + k];
        }
        if (outPos >= chunkEnd) break;
      }
    }
    pos = blockEnd;
  }
  return outPos == dst.size();
}
#endif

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
#ifdef _WIN32
  DECOMPRESSOR_HANDLE decoder{};
  ensure(CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&decoder)!=0);
  size_t written=0;
  bool ok=Decompress(decoder,compressed.data(),compressed.size(),content.data(),content.size(),&written)!=0;
  CloseDecompressor(decoder);
  ensure(ok&&written==content.size());
#else
  ensure(decompressXpressHuff(
      {reinterpret_cast<const uint8_t*>(compressed.data()), compressed.size()},
      {reinterpret_cast<uint8_t*>(content.data()), content.size()}));
#endif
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
