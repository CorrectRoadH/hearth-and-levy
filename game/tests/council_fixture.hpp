#pragma once
#include "town_fixture.hpp"

namespace council_test {
using namespace town_test;

inline Command transmitted(const Command &command) {
  wire::Writer out(wire::Message::Order);
  out.command(command);
  wire::Reader in(out.data);
  auto copy = in.command();
  in.finish();
  check(copy.verb == command.verb && copy.value == command.value && copy.target == command.target &&
            copy.serial == command.serial && copy.ids == command.ids,
        "order changed in transit");
  return copy;
}

struct CouncilGame : Game {
  const Leadership &l = t.leader;
  const Errand &e = t.errand;
  Command leader(LeadershipOrder action, int target) const {
    Command c{Verb::Leadership, int(action), target};
    c.serial = l.serial;
    return transmitted(c);
  }
  Command errand(int target, int action = 0) const {
    Command c{Verb::Errand, action, target};
    c.serial = e.serial;
    return transmitted(c);
  }
  void mirror() const {
    for (int owner = 0; owner < 2; ++owner) {
      auto &original = host.view(owner);
      auto message = snapshot(w, original, owner);
      World view(w.config, [](World &v) { v.managed = true; });
      TownView copy;
      wire::Reader packet(message.data);
      receiveView(packet, view, copy, owner);
      check(copy.leader == original.leader && copy.errand == original.errand &&
                copy.heldCoins == original.heldCoins && copy.adults == original.adults &&
                copy.families == original.families && copy.history == original.history,
            "council ledger corrupted in transit");
      check(!view.sides[1 - owner].stock[3], "other treasury leaked");
    }
  }
};
} // namespace council_test
