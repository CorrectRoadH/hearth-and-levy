#pragma once
#include "rts/rules.hpp"
#include <vector>

namespace battle::rts {
// A dated account delivered at home, never a live reference into rival state.
// A patrol can be sighted on an otherwise empty stretch of road.
struct ScoutReport {
  Point point{};
  int observed = 0, returned = 0, resident = 0, hostiles = 0;
  Kind site = Kind::Count;
  int owner = -1;
  bool turnedBack = false;
  bool operator==(const ScoutReport &) const = default;
};

// Only the host knows the route and any undelivered observations. A new
// contract for the same resident must never resume a cancelled journey.
struct ScoutRun {
  int nextTrip = 0, trips = 0;
  int ticket = 0, turnBy = 0, lastProgress = 0, runUntil = 0;
  int waypoint = 0, rank = 0;
  bool returning = false, distant = false;
  Point lastStep{};
  std::vector<Point> road;
  ScoutReport notes;

  bool assigned(int id, int contract) const {
    return ticket && ticket == contract && notes.resident == id;
  }
  uint64_t digest(uint64_t value) const;
};
} // namespace battle::rts
