#include "session.hpp"

namespace battle::rts {
namespace {
using namespace wire;
constexpr int duration = 20;
constexpr std::array<std::string_view, 4> outcomes{
    "", "Everyone agreed. Normal speed resumed.", "Request declined. Speed unchanged.",
    "Request closed. Speed unchanged."};
}

void Session::requestNormal() {
  if (!world || world->finished() || speed == 1.f)
    return;
  if (!online()) {
    rate(1.f);
    return;
  }
  voteNormal(true);
}

void Session::voteNormal(bool approve) {
  if (!world || !online() || world->finished() || speed == 1.f)
    return;
  if (ballot.pending() ? !ballot.needs(local) : !approve)
    return;
  if (authority())
    cast(local, ballot.serial, approve);
  else {
    Writer vote(Message::ClockRequest);
    vote.integer(ballot.serial);
    vote.byte(approve);
    io.send(0, vote.data);
  }
}

// Only the host constructs the electorate. A delayed reply cannot approve
// the next request and disconnecting a voter never turns silence into consent.
void Session::cast(int seat, uint32_t serial, bool approve) {
  if (mode != Mode::Host || !world || world->finished() || speed == 1.f || seat < 0 || seat >= players)
    return;
  if (!serial) {
    if (!approve || ballot.pending() || clock < canPropose[seat])
      return;
    int voters = 1;
    for (int p : peers)
      if (p > 0)
        voters |= 1 << p;
    if (!(voters & (1 << seat)))
      return;
    if (!++nextBallot)
      ++nextBallot;
    ballot = {nextBallot, seat, voters, 0, clock + duration};
    canPropose[seat] = clock + 5;
  } else if (serial != ballot.serial || !ballot.needs(seat) || clock >= ballot.deadline)
    return;
  if (!approve)
    return sendBallot(2);
  ballot.yes |= 1 << seat;
  if (ballot.yes != ballot.voters)
    return sendBallot();
  speed = 1.f;
  pause(paused);
  sendBallot(1);
}

void Session::sendBallot(int outcome) {
  Writer state(Message::ClockBallot);
  state.byte(outcome);
  if (!outcome) {
    state.integer(ballot.serial);
    state.byte(ballot.proposer);
    state.byte(ballot.voters);
    state.byte(ballot.yes);
    state.byte(secondsLeft());
  } else {
    ballot = {};
    message(std::string(outcomes[outcome]));
  }
  broadcast(state);
}

void Session::readBallot(Reader &r) {
  const unsigned outcome = r.byte();
  if (!world || outcome >= outcomes.size())
    throw Error{};
  if (!outcome) {
    Ballot b{r.integer(), r.byte(), r.byte(), r.byte(), 0};
    const int left = r.byte();
    if (!b.serial || b.proposer >= players || b.voters >= (1 << players) || !(b.voters & 1) ||
        !(b.voters & (1 << local)) || !(b.yes & (1 << b.proposer)) || (b.yes & ~b.voters) ||
        b.yes == b.voters || left > duration)
      throw Error{};
    b.deadline = clock + left;
    ballot = b;
  } else {
    ballot = {};
    message(std::string(outcomes[outcome]));
  }
  r.finish();
}
} // namespace battle::rts
