#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace battle {
// Reads the Windows Compression API's XPRESS Huffman container. The packs were
// written with that API and load on systems which do not provide it.
std::vector<char> unpackXpress(std::span<const uint8_t> packed, size_t size);
}  // namespace battle
