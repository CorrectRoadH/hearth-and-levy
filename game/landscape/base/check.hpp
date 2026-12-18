// Turns what the library reports into an exception.
#pragma once
#include <iso/iso.h>

#include <stdexcept>

namespace game {

inline void check(iso_result result) {
  if (result != ISO_OK) throw std::runtime_error(iso_last_error());
}

}  // namespace game
