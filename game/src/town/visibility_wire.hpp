#pragma once
#include "rts/wire.hpp"
#include <cstring>

namespace battle::rts::wire {
// Every view is self-contained, including the first view for a new guest.
// Two bits select hidden, explored or visible. In run mode the remaining
// six bits hold lengths 1..63 or introduce a 16-bit extension from 64.
enum class FogEncoding : uint8_t { Packed, Runs };
inline constexpr size_t packedFogBytes = Vision::area / 4;
static_assert(Vision::area <= 64 + 65535);

inline void writeVisibility(Writer &out, const Vision &view) {
  const auto *cells = view.tiles.data();
  const auto start = out.data.size();
  out.byte(int(FogEncoding::Runs));
  for (size_t i = 0; i < Vision::area;) {
    const uint8_t value = cells[i];
    if (value > 2)
      throw Error{};
    // Unexplored territory often spans tens of thousands of cells.
    const uint64_t repeated = uint64_t(value) * 0x0101010101010101ull;
    size_t end = i + 1;
    while (end + 8 <= Vision::area) {
      uint64_t next;
      std::memcpy(&next, cells + end, sizeof(next));
      if (next != repeated)
        break;
      end += 8;
    }
    while (end < Vision::area && cells[end] == value)
      ++end;
    const int length = int(end - i);
    out.byte((value << 6) | std::min(63, length - 1));
    if (length >= 64)
      out.small(length - 64);
    i = end;
    if (out.data.size() - start < 1 + packedFogBytes)
      continue;
    // A highly fragmented front must never cost more than a packed map.
    out.data.resize(start);
    out.byte(int(FogEncoding::Packed));
    for (size_t k = 0; k < Vision::area; k += 4) {
      if (std::max({cells[k], cells[k + 1], cells[k + 2], cells[k + 3]}) > 2)
        throw Error{};
      out.byte(cells[k] | (cells[k + 1] << 2) | (cells[k + 2] << 4) | (cells[k + 3] << 6));
    }
    break;
  }
}

inline void readVisibility(Reader &in, Vision &view) {
  const auto encoding = FogEncoding(in.byte());
  auto cells = view.tiles.begin();
  if (encoding == FogEncoding::Packed) {
    for (size_t i = 0; i < Vision::area; i += 4) {
      const int packed = in.byte();
      if ((packed & (packed >> 1) & 0x55) != 0)
        throw Error{};
      for (int j = 0; j < 4; ++j)
        cells[i + j] = uint8_t((packed >> (2 * j)) & 3);
    }
    return;
  }
  if (encoding != FogEncoding::Runs)
    throw Error{};
  const auto before = in.remaining().size();
  for (size_t i = 0; i < Vision::area;) {
    const int tag = in.byte();
    const uint8_t value = uint8_t(tag >> 6);
    size_t length = (tag & 63) + 1;
    if (length == 64)
      length += in.small();
    if (value > 2 || length > Vision::area - i || before - in.remaining().size() >= packedFogBytes)
      throw Error{};
    std::fill_n(cells + i, length, value);
    i += length;
  }
}
} // namespace battle::rts::wire
