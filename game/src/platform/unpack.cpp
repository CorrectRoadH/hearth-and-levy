#include "unpack.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace battle {
namespace {
constexpr size_t blockSize = 65536, symbolCount = 512, tableBytes = symbolCount / 2;
constexpr int tableBits = 15;
constexpr size_t tableSize = size_t(1) << tableBits;
[[noreturn]] void damaged() { throw std::runtime_error("Damaged compressed art"); }

struct Entry {
  uint16_t symbol;
  uint8_t bits;
};
using Table = std::array<Entry, tableSize>;

void build(Table& table, std::span<const uint8_t> lengths) {
  size_t at = 0;
  for (int bits = 1; bits <= tableBits; ++bits)
    for (size_t symbol = 0; symbol < symbolCount; ++symbol) {
      if (((lengths[symbol / 2] >> (symbol % 2 * 4)) & 15) != bits)
        continue;
      const size_t span = tableSize >> bits;
      if (at + span > tableSize)
        damaged();
      std::fill_n(table.begin() + ptrdiff_t(at), span, Entry{uint16_t(symbol), uint8_t(bits)});
      at += span;
    }
  // A block with a single symbol leaves half of the table unused.
  std::fill(table.begin() + ptrdiff_t(at), table.end(), Entry{0, 0});
}

// Codes come in little endian 16 bit words. The bytes of a long match sit
// between those words, so the reader keeps one word of lookahead.
class Reader {
 public:
  explicit Reader(std::span<const uint8_t> bytes) : in(bytes) {}
  std::span<const uint8_t> take(size_t count) {
    if (count > in.size() - at)
      damaged();
    at += count;
    return in.subspan(at - count, count);
  }
  uint32_t byte() { return take(1)[0]; }
  uint32_t word() {
    const auto pair = take(2);
    return pair[0] | uint32_t(pair[1]) << 8;
  }
  void start() {
    bits = word() << 16;
    bits |= word();
    spare = 16;
  }
  uint32_t peek(int count) const { return bits >> (32 - count); }
  void consume(int count) {
    bits <<= count;
    spare -= count;
    if (spare < 0) {
      bits |= word() << -spare;
      spare += 16;
    }
  }

 private:
  std::span<const uint8_t> in;
  size_t at = 0;
  uint32_t bits = 0;
  int spare = 0;
};

size_t matchLength(Reader& in, size_t code) {
  if (code == 15) {
    code = in.byte();
    if (code == 255) {
      code = in.word();
      if (!code) {
        code = in.word();
        code |= size_t(in.word()) << 16;
      }
      if (code < 15)
        damaged();
      code -= 15;
    }
    code += 15;
  }
  return code + 3;
}

void unpackChunk(std::span<const uint8_t> packed, std::span<char> result) {
  const auto table = std::make_unique<Table>();
  Reader in(packed);
  char* const begin = result.data();
  char* const end = begin + result.size();
  for (char* out = begin; out < end;) {
    build(*table, in.take(tableBytes));
    in.start();
    const char* const blockEnd = out + std::min(blockSize, size_t(end - out));
    while (out < blockEnd) {
      const Entry entry = (*table)[in.peek(tableBits)];
      if (!entry.bits)
        damaged();
      in.consume(entry.bits);
      if (entry.symbol < 256) {
        *out++ = char(entry.symbol);
        continue;
      }
      const size_t length = matchLength(in, entry.symbol & 15);
      const int offsetBits = (entry.symbol - 256) >> 4;
      size_t offset = size_t(1) << offsetBits;
      if (offsetBits) {
        offset |= in.peek(offsetBits);
        in.consume(offsetBits);
      }
      if (offset > size_t(out - begin) || length > size_t(end - out))
        damaged();
      const char* from = out - offset;
      if (offset >= length)
        std::memcpy(out, from, length);
      else
        for (size_t i = 0; i < length; ++i)
          out[i] = from[i];
      out += length;
    }
  }
}
}  // namespace

std::vector<char> unpackXpress(std::span<const uint8_t> packed, size_t size) {
  // Magic, header size, checksum and algorithm, then the total size and the
  // size of a chunk. Each chunk follows its own 32 bit length.
  struct Header {
    uint8_t magic[4];
    uint16_t bytes;
    uint8_t checksum, algorithm;
    uint64_t total, chunk;
  } header;
  static_assert(sizeof(Header) == 24);
  constexpr uint8_t magic[]{0x0a, 0x51, 0xe5, 0xc0}, huffman = 4;
  if (packed.size() < sizeof(header))
    damaged();
  std::memcpy(&header, packed.data(), sizeof(header));
  if (std::memcmp(header.magic, magic, sizeof(magic)) || header.bytes != sizeof(header) ||
      header.algorithm != huffman || header.total != size || !header.chunk)
    damaged();
  std::vector<char> result(size);
  Reader in(packed.subspan(sizeof(header)));
  for (size_t done = 0; done < size;) {
    const size_t length = in.word() | in.word() << 16;
    const size_t part = size_t(std::min<uint64_t>(header.chunk, size - done));
    const auto body = in.take(length);
    const std::span<char> out(result.data() + done, part);
    // Data that did not shrink is stored as it was.
    if (length == part)
      std::memcpy(out.data(), body.data(), part);
    else
      unpackChunk(body, out);
    done += part;
  }
  return result;
}
}  // namespace battle
