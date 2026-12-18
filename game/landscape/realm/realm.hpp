// Keeps the world around someone loaded: first the species that grow there, then the land with all that stands on it.
#pragma once
#include <iso/iso.h>

#include <future>
#include <map>
#include <optional>

#include "land/planter.hpp"
#include "realm/flora.hpp"

namespace game {

iso_engine* createLandscape(iso_engine* engine);

class Realm {
 public:
  // Makes the soils and an empty world.
  explicit Realm(iso_engine* engine);

  // Call this before every frame with the place to be at. Never waits for anything. Returns whether there is land to
  // be seen at all.
  bool follow(double x, double z);
  // How much of the first land is there, from 0 to 1.
  double progress() const { return progress_; }

 private:
  // What somebody finds who walks ahead and looks at the land before it is shown. Runs in the background.
  struct Survey {
    Place2 origin;                     // the first chunk of the window that it was made for
    std::vector<uint32_t> here, ahead;  // the species in that window, and a good way beyond
    struct Ground {
      std::vector<float> heights;
      std::vector<uint8_t> soil;
    };
    std::map<Place2, Ground> grounds;  // of the chunks that were not shown yet
  };
  Survey look(Place2 origin, std::optional<Place2> shown);
  void bring();

  iso_engine* engine_;
  Flora flora_;
  Planter planter_;  // only for the survey, and for whoever reads it while none is under way
  std::future<Survey> coming_;
  std::optional<Survey> survey_;
  std::optional<Place2> shown_;  // the first chunk of the window on screen
  double progress_ = 0;
};

}  // namespace game
