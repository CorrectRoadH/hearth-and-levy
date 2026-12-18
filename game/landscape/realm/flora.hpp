// Grows the species of the map, each once, when someone comes near the places where they live. Packed as they are,
// all of them fit into memory together, so none is ever thrown away.
#pragma once
#include <iso/iso.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace game {

class Flora {
 public:
  // The engine needs a world already.
  explicit Flora(iso_engine* engine);
  ~Flora();

  // Starts to grow these in the background, in this order, unless that has been done before.
  void sow(std::span<const uint32_t> species);
  // The number that the engine knows a species by, or 0 as long as it cannot be planted.
  iso_species ready(uint32_t species);

 private:
  struct Entry {
    bool is_sown = false, is_ready = false;
    std::atomic<iso_species> number = 0;
  };
  void work();
  void grow(uint32_t species);

  iso_engine* engine_;
  std::vector<Entry> entries_;  // as many as there are species
  std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<uint32_t> waiting_;
  std::string error_;
  bool ends_ = false;
  std::vector<std::thread> gardeners_;
};

}  // namespace game
