#include "town_fixture.hpp"
#include "town/visibility_wire.hpp"
#include <limits>

using namespace town_test;
namespace {
using namespace battle::rts::wire;

template <class Test> void rejects(Test test, const char *why) {
  try {
    test();
  } catch (const Error &) {
    return;
  }
  check(false, why);
}

void coordinates() {
  for (float x : {-edge, edge})
    for (float z : {-edge, edge}) {
      const Point from{x, z}, to{-x, -z};
      Writer packet(Message::Order);
      Command command{Verb::WallLine};
      command.p = from;
      command.end = to;
      packet.command(command);
      Reader reader(packet.data);
      auto roundTrip = reader.command();
      check(roundTrip.p == from && roundTrip.end == to, "map corner did not survive a command");
      reader.finish();
    }
  for (float value : {-edge - .001f, edge + .001f, std::numeric_limits<float>::infinity(),
                      std::numeric_limits<float>::quiet_NaN()}) {
    for (Point where : {Point{value, 0}, Point{0, value}}) {
      Writer bad(Message::Order);
      bad.point(where);
      rejects(
          [&] {
            Reader reader(bad.data);
            reader.point();
          },
          "invalid coordinate crossed wire");
    }
  }
}

size_t roundTrip(const Vision &source, FogEncoding expected) {
  Writer message(Message::View);
  size_t header = message.data.size();
  writeVisibility(message, source);
  check(message.data.at(header) == int(expected), "unexpected fog encoding");
  const auto bytes = message.data.size() - header;
  check(bytes <= packedFogBytes + 1, "fog bigger than packed map");
  message.integer(123456);
  Vision result;
  result.tiles.fill(1);
  Reader in(message.data);
  readVisibility(in, result);
  check(result.tiles == source.tiles && in.integer() == 123456, "fog altered the map or following entity");
  in.finish();
  return bytes;
}

void compression() {
  static_assert(sizeof(Vision) < 128 && sizeof(Neighbours) < 128);
  Vision view;
  for (uint8_t level = 0; level <= 2; ++level) {
    view.tiles.fill(level);
    check(roundTrip(view, FogEncoding::Runs) == 4, "uniform map costs more than one run");
  }
  view.tiles.fill(0);
  size_t i = 0;
  for (int count : {1, 63, 64, 65, 255, 256, 257, 1023, 1024}) {
    std::fill_n(view.tiles.begin() + i, count, uint8_t(1));
    i += count;
    view.tiles[i++] = 2;
  }
  roundTrip(view, FogEncoding::Runs);
  view.tiles.fill(0);
  view.reveal({edge - 5, edge - 7}, 20);
  view.reveal({-edge + 6, -edge + 2}, 12);
  view.remember();
  view.reveal({-121, 110}, 32);
  const auto bytes = roundTrip(view, FogEncoding::Runs);
  check(bytes < packedFogBytes / 8, "sparse frontier failed to compress");
  for (size_t n = 0; n < Vision::area; ++n)
    view.tiles[n] = uint8_t(n % 3);
  check(roundTrip(view, FogEncoding::Packed) == packedFogBytes + 1,
        "fragmented fog should use packed form");
  std::printf("Corner exploration fog %zu bytes, packed limit %zu bytes\n", bytes, packedFogBytes + 1);

  auto invalid = [&](std::initializer_list<uint8_t> bytes) {
    Writer packet(Message::View);
    packet.data.insert(packet.data.end(), bytes.begin(), bytes.end());
    rejects(
        [&] {
          Reader reader(packet.data);
          readVisibility(reader, view);
          reader.finish();
        },
        "invalid fog accepted");
  };
  invalid({2});
  invalid({0, 3});
  invalid({0, 0xc0});
  invalid({1, 0xc1});
  invalid({1, 63});
  invalid({1, 63, 255, 255});
  invalid({1, 0});
  view.tiles.fill(0);
  view.tiles[0] = 3;
  rejects(
      [&] {
        Writer out(Message::View);
        writeVisibility(out, view);
      },
      "host sent a reserved state");
}

void explored() {
  Vision home, ally, stranger;
  const Point east{edge, edge}, west{-edge, -edge};
  home.reveal(east, 5);
  ally.reveal(west, 5);
  check(home.at(east) == 2 && !home.at(west) && ally.at(west) == 2 && !ally.at(east),
        "opposite corners aliased");
  home.share(ally);
  check(home.at(west) == 2 && ally.at(east) == 2 && !stranger.at(east),
        "ally visibility missing or leaked");
  home.remember();
  ally.remember();
  check(home.at(east) == 1 && home.at(west) == 1, "explored terrain lost");
  auto copy = home;
  copy.reveal(west, 4);
  copy.tiles[Vision::cell({0, 0})] = 2;
  check(home.at(west) == 1 && !home.at({0, 0}), "shared fog storage");
  copy.remember();
  check(copy.at(west) == 1 && copy.at({0, 0}) == 1, "temporary visibility survived");
}

void contacts() {
  const Point hill{-edge + 2, edge - 2}, gate{edge - 2, -edge + 2};
  Neighbours nearby;
  nearby.reset(maxObjects);
  nearby.addTerrain(maxObjects - 1, hill);
  nearby.add(17, hill, .32f);
  nearby.add(18, hill, .51f);
  auto count = [&](Point p) {
    int seen = 0;
    nearby.contacts(p, 1, [&](int) { ++seen; });
    return seen;
  };
  auto tree = [&] {
    int found = 0;
    nearby.terrainAround(hill, 1, [&](int id) { found = id; });
    return found;
  };
  check(count(hill) == 2 && !count(gate) && tree() == maxObjects - 1, "lost overlapping neighbours");
  nearby.reset(maxObjects, false);
  nearby.add(18, gate, .51f);
  check(!count(hill) && count(gate) == 1 && tree() == maxObjects - 1, "stale bucket or lost tree");
  nearby.reset(maxObjects, false);
  check(!count(gate) && tree() == maxObjects - 1, "departed cart blocked gate");
  nearby.reset(maxObjects);
  check(!tree(), "terrain refresh kept felled tree");
}

void network() {
  Game g;
  for (float x : {-edge, edge}) {
    int id = g.w.spawn(House, 0, {x * .99f, edge - 12.27f});
    auto &house = g.w.objects[id];
    house.street = {{x, edge - 12}, {x, edge - 9.5f}};
    house.traffic = 43;
  }
  const int rival = g.host.view(1).adults.front().id;
  g.w.objects[rival].p = {edge - 1.f, -edge + 1.f};
  World guest(config(), [](World &copy) { copy.managed = true; });
  TownView ledger;
  auto receive = [&] {
    auto packet = snapshot(g.w, g.t, 0);
    check(packet.data[5] == 25, "unexpected town ledger version");
    Reader reader(packet.data);
    receiveView(reader, guest, ledger, 0);
    check(guest.sight[0].tiles == g.w.sight[0].tiles, "host and guest fog differ");
    for (auto id : g.w.structures) {
      auto &house = g.w.objects[id];
      if (house.street.empty())
        continue;
      check(guest.objects[id].street == house.street && guest.objects[id].traffic == 32,
            "street wrapped around the map or lost wear grade");
    }
    return packet;
  };
  auto packet = receive();
  check(!guest.valid(rival), "undiscovered resident leaked through fog");
  for (auto version : {uint8_t(23), uint8_t(24)}) {
    packet.data[5] = version;
    rejects(
        [&] {
          Reader old(packet.data);
          receiveView(old, guest, ledger, 0);
        },
        "older ledger accepted as a hero-aware town view");
  }
  g.w.sight[0].reveal(g.w.objects[rival].p, 4);
  receive();
  check(guest.valid(rival) && !ledger.find(rival),
        "visible opponent missing or private resident ledger leaked");
  g.w.sight[0].remember();
  receive();
  check(!guest.valid(rival), "outdated foreign resident stayed visible");
}
} // namespace
int main() {
  coordinates();
  compression();
  explored();
  contacts();
  network();
  std::puts("Map edges, visibility runs, hostile packets and owner-specific sight passed.");
}
