#pragma once
#include "play/architecture.hpp"
#include "play/daylight.hpp"
#include "rts/woodland.hpp"
#include <memory>

namespace frontier_test {
// Optional camera for the real match in test_field_armies. It can only
// read the host's view and never changes a tick, order, unit or resource.
class FieldViews {
public:
  FieldViews(const std::filesystem::path &art, const std::filesystem::path &destination);
  void sample(const battle::rts::World &, int attackTick);

private:
  std::filesystem::path output;
  battle::Screen screen{2560, 1440, {{0, 1.4, 0}, 1, 32}};
  std::unique_ptr<iso_engine, decltype(&iso_engine_destroy)> gpu{nullptr, iso_engine_destroy};
  iso_frame frame = ISO_INIT(iso_frame);
  battle::rts::Daylight daylight;
  std::unique_ptr<battle::rts::Actors> scene;
  std::unique_ptr<battle::Landscape> land;
  std::unique_ptr<battle::rts::Woodland> woods;
  void shot(const battle::rts::World &, const char *, battle::Point, float height, int heading);
};
} // namespace frontier_test
