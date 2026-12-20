#include "session.hpp"
#include "save_file.hpp"
#include "town/view.hpp"
#include <algorithm>
#include <chrono>
#include <format>

namespace battle::rts {
namespace {
using namespace wire;

// The world digest covers hidden movement and combat orders. Each private view
// adds its owner's contracts, goods, household accounts, scouting and treaties.
// These checks detect replay drift, not the identity of a player.
uint64_t fingerprint(const World &w, const Community &town) {
  uint64_t sum = town.scoutDigest(w.digest());
  for (int i = 0; i < players; ++i) {
    if (!w.config.slots[i].active())
      continue;
    const auto packet = snapshot(w, town.view(i), i);
    for (auto value : packet.data)
      sum = (sum ^ value) * 1099511628211ull;
  }
  return sum;
}

uint64_t checksum(std::span<const uint8_t> bytes) {
  uint64_t sum = 14695981039346656037ull;
  for (auto value : bytes)
    sum = (sum ^ value) * 1099511628211ull;
  return sum;
}
} // namespace

void Session::record(Issued &&action) {
  if (lostHistory)
    return;
  const size_t ids = action.cmd.ids.size();
  if (journal.size() >= orderLimit || ids > idLimit - journalIds) {
    lostHistory = true;
    message("This match has reached the save history limit.");
    return;
  }
  journalIds += ids;
  journal.push_back({world->tick, std::move(action)});
}

bool Session::saveTown(const std::filesystem::path &path) {
  auto reject = [this](std::string why) {
    message(std::move(why));
    return false;
  };
  if (!authority() || !community)
    return reject("Only the host can save a town.");
  if (world->finished())
    return reject("The match has ended.");
  if (lostHistory || leavers || world->tick > saves::maxTicks)
    return reject("Save before a player leaves or the history limit is reached.");
  if (!batch.empty())
    return reject("Let pending orders complete a turn before saving.");
  for (int i = 0; i < players; ++i)
    if (community->view(i).control.resident)
      return reject("Return everyone to town view before saving.");
  try {
    Writer file(Message::TownSave);
    file.byte(mode == Mode::Host);
    file.settings(settings);
    file.integer(world->tick);
    file.hash(fingerprint(*world, *community));
    file.integer(uint32_t(journal.size()));
    for (const auto &entry : journal) {
      file.integer(entry.tick);
      file.byte(entry.order.slot);
      file.command(entry.order.cmd);
    }
    file.hash(checksum(std::span<const uint8_t>(file.data).subspan(5)));
    saves::write(path, file.data);
    message(mode == Mode::Host ? "Hosted town saved." : "Local town saved.");
    return true;
  } catch (...) {
    return reject("Could not write the town save.");
  }
}

bool Session::restoreSeats(const Recovery &next) {
  if (!authority() || next.hosted != (mode == Mode::Host) || (next.hosted && world)) {
    message(next.hosted ? "Host a lobby to restore this town." : "Return to local play to restore this town.");
    return false;
  }
  if (!next.hosted)
    return true;
  for (int i = 0; i < players; ++i) {
    const auto &saved = next.settings.slots[i];
    const auto &here = settings.slots[i];
    if (saved.seat != Seat::Human && here.seat != Seat::Human)
      continue;
    if (saved.seat != Seat::Human || here.seat != Seat::Human || !here.ready ||
        saved.hero != here.hero || saved.name != here.name || saved.team != here.team || saved.faction != here.faction ||
        (i && std::ranges::count(peers, i) != 1)) {
      message(std::format("Seat {} needs the same player, role, faction and team, ready.", i + 1));
      return false;
    }
  }
  return true;
}

bool Session::stageTown(Reader &file) {
  if (file.type != Message::TownSave || file.remaining().size() < 8)
    throw Error{};
  auto next = std::make_unique<Recovery>();
  const auto body = file.remaining();
  const auto hosted = file.byte();
  if (hosted > 1)
    throw Error{};
  next->hosted = hosted != 0;
  next->settings = file.settings();
  const auto &options = next->settings;
  if (!options.valid())
    throw Error{};
  for (int i = 0; i < players; ++i)
    if (const auto &seat = options.slots[i]; seat.seat == Seat::Human &&
        (!seat.ready || seat.name.empty() || (i && !hosted)))
      throw Error{};
  const uint32_t end = file.integer();
  next->check = file.hash();
  const uint32_t count = file.integer();
  if (end > saves::maxTicks || count > orderLimit || count > file.remaining().size() / 20)
    throw Error{};
  next->end = int(end);
  next->actions.reserve(count);
  int batchCount = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const auto tick = file.integer();
    const int slot = file.byte();
    if (slot >= players || options.slots[slot].seat != Seat::Human || tick >= end)
      throw Error{};
    if (i && int(tick) < next->actions.back().tick)
      throw Error{};
    batchCount = i && int(tick) == next->actions.back().tick ? batchCount + 1 : 1;
    if (batchCount > 96)
      throw Error{};
    next->actions.push_back({int(tick), {slot, file.command()}});
    next->ids += next->actions.back().order.cmd.ids.size();
    if (next->ids > idLimit)
      throw Error{};
  }
  if (file.hash() != checksum(body.first(body.size() - 8)))
    throw Error{};
  file.finish();
  return stageWorld(std::move(next));
}

bool Session::startFromLobby() {
  if (!settings.muster)
    return start();
  if (!canStart(true))
    return false;
  auto next = std::make_unique<Recovery>();
  next->fresh = true;
  next->hosted = mode == Mode::Host;
  next->settings = settings;
  next->end = Community::musterTicks;
  return stageWorld(std::move(next));
}

bool Session::stageWorld(std::unique_ptr<Recovery> next) {
  const auto &options = next->settings;
  const int startTick = options.muster ? Community::musterTicks : 0;
  if (next->end < startTick || (!next->actions.empty() && next->actions.front().tick < startTick))
    throw Error{};
  if (!restoreSeats(*next))
    return false;

  // Allocate a separate world. No caller sees its intermediate state and an
  // invalid file cannot overwrite an active local town or any player's books.
  next->world = std::make_unique<World>(options, Community::found);
  next->community = std::make_unique<Community>(*next->world);
  if (next->world->finished())
    throw Error{};
  recovery = std::move(next);
  return true;
}

bool Session::restoreTown(const std::filesystem::path &path) {
  if (!authority() || world || restoring())
    return false;
  try {
    auto raw = saves::read(path);
    Reader file(raw);
    return stageTown(file);
  } catch (...) {
    message("No compatible town save was found.");
    return false;
  }
}

void Session::cancelRestore() {
  message(mustering() ? "Muster cancelled." : "Restore cancelled.");
  recovery.reset();
}

int Session::restorePercent() const {
  if (!recovery)
    return 0;
  return recovery->end ? recovery->world->tick * 100 / recovery->end : 100;
}

bool Session::restoreStep(bool all) {
  using Clock = std::chrono::steady_clock;
  const auto sliceEnd = Clock::now() + std::chrono::milliseconds(7);
  try {
    auto &next = *recovery;
    if (next.hosted && !restoreSeats(next)) {
      recovery.reset();
      return false;
    }
    while (next.world->tick < next.end) {
      while (next.next < next.actions.size() && next.actions[next.next].tick == next.world->tick) {
        const auto &order = next.actions[next.next++].order;
        if (!next.community->request(order.slot, order.cmd).empty())
          throw Error{};
      }
      if (next.settings.muster && next.world->tick < Community::musterTicks)
        next.community->stepMuster(next.opening);
      else
        next.community->step();
      if (next.world->finished())
        throw Error{};
      if (!all && Clock::now() >= sliceEnd)
        return false;
    }
    const bool fresh = next.fresh;
    if (next.next != next.actions.size() || (!fresh && fingerprint(*next.world, *next.community) != next.check))
      throw Error{};
    Writer found(Message::Found);
    found.settings(next.settings);
    if(mode==Mode::Host)found.canopy(next.world->canopy);
    community.reset();
    settings = std::move(next.settings);
    world = std::move(next.world);
    community = std::move(next.community);
    journal = std::move(next.actions);
    journalIds = next.ids;
    lostHistory = false;
    recovery.reset();
    batch.clear();
    leavers = 0;
    incoming.clear();
    privateView = {};
    accumulated = alpha = 0;
    verified = 0;
    speed = 1;
    resetBallot();
    // Guests receive only their own final snapshot, never the order history.
    broadcast(found);
    publish();
    paused = false;
    if (fresh)
      message("Your watch has assembled.");
    else {
      pause(true);
      message("Town restored. Press Space to resume.");
    }
    return true;
  } catch (...) {
    message(mustering() ? "The army could not assemble." : "This town did not restore correctly.");
    recovery.reset();
    return false;
  }
}
} // namespace battle::rts
