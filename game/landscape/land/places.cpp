#include "land/places.hpp"

namespace game {

const std::vector<Place> places = {
    {.name = "garden",
     .title = "The Apple Garden",
     .at = {-560, 135},
     .features = {
         {.species = "appletree", .count = 1, .shape = Shape::clump, .spot = {1.9, 2.5}, .reach = 0, .scale = {0.95, 0.95}, .is_fixed = true},
         {.species = "boulder", .count = 1, .shape = Shape::clump, .spot = {-2.5, 2.3}, .reach = 0, .scale = {0.85, 0.85}, .is_fixed = true},
         {.species = "mossrock", .count = 2, .shape = Shape::clump, .spot = {-1.6, 1.5}, .reach = 0.35, .scale = {0.4, 0.55}, .is_fixed = true},
         {.species = "mossrock", .count = 2, .shape = Shape::clump, .spot = {3.1, 1.3}, .reach = 0.5, .scale = {0.35, 0.6}, .is_fixed = true},
         {.species = "riverstone", .count = 9, .shape = Shape::clump, .spot = {-1.9, 1}, .reach = 0.9, .scale = {0.4, 1}, .is_fixed = true},
         {.species = "riverstone", .count = 7, .shape = Shape::clump, .spot = {2.5, 0.8}, .reach = 0.8, .scale = {0.4, 0.9}, .is_fixed = true},
         {.species = "ladyfern", .count = 4, .shape = Shape::clump, .spot = {-3.1, 1.2}, .reach = 0.6, .scale = {0.6, 0.9}, .is_fixed = true},
         {.species = "ladyfern", .count = 3, .shape = Shape::clump, .spot = {3.2, 2.3}, .reach = 0.5, .scale = {0.6, 0.9}, .is_fixed = true},
         {.species = "lavender", .count = 9, .shape = Shape::clump, .spot = {-1.2, 2.3}, .reach = 0.6, .scale = {0.9, 1.2}, .is_fixed = true},
         {.species = "daisy", .count = 11, .shape = Shape::clump, .spot = {1.4, 1.2}, .reach = 0.9, .scale = {0.65, 0.95}, .is_fixed = true},
         {.species = "daisy", .count = 7, .shape = Shape::clump, .spot = {-2.7, -0.4}, .reach = 0.9, .scale = {0.65, 0.95}, .is_fixed = true},
         {.species = "cornflower", .count = 8, .shape = Shape::clump, .spot = {2.7, -0.5}, .reach = 0.8, .scale = {0.6, 0.85}, .is_fixed = true},
         {.species = "poppy", .count = 6, .shape = Shape::clump, .spot = {-2.1, -1.1}, .reach = 0.9, .scale = {0.5, 0.7}, .is_fixed = true},
         {.species = "hazel", .count = 1, .shape = Shape::clump, .spot = {-3.4, -0.35}, .reach = 0, .scale = {0.65, 0.65}, .is_fixed = true},
     }},
    {.name = "shore",
     .title = "Stillmere Shore",
     .at = {-556, 118},
     .features = {
         {.species = "boulder", .count = 7, .from = 9, .to = 20, .scale = {0.9, 1.7}},
         {.species = "daisy", .count = 130, .from = 4, .to = 24, .scale = {0.8, 1.2}},
     }},
    {.name = "green",
     .title = "Goldacre Green",
     .at = {470, 150},
     .features = {
         {.species = "walnut", .count = 1, .shape = Shape::behind, .from = 11, .scale = {1, 1}, .is_fixed = true},
         {.species = "poppy", .count = 220, .from = 6, .to = 25, .scale = {0.8, 1.2}},
         {.species = "cornflower", .count = 160, .from = 6, .to = 25, .scale = {0.8, 1.2}},
     }},
    {.name = "ford",
     .title = "Millford",
     .at = {158, 78},
     .features = {
         {.species = "riverstone", .count = 46, .from = 5, .to = 30, .scale = {0.5, 1.5}},
         {.species = "hawthorn", .count = 5, .from = 14, .to = 24, .scale = {0.8, 1.1}},
     }},
    {.name = "hollow",
     .title = "The Hollow Chestnut",
     .at = {-1480, -230},
     .features = {
         {.species = "chestnut", .count = 1, .shape = Shape::behind, .from = 12, .scale = {1.4, 1.4}, .is_fixed = true},
         {.species = "mossylog", .count = 5, .from = 8, .to = 20, .scale = {1.2, 1.9}},
         {.species = "ostrichfern", .count = 60, .from = 8, .to = 24, .scale = {0.8, 1.2}},
     }},
    {.name = "dell",
     .title = "Bluebell Dell",
     .at = {-1394, 660},
     .features = {
         {.species = "mossrock", .count = 9, .from = 12, .to = 28, .scale = {0.7, 1.5}},
         {.species = "bluebell", .count = 2600, .from = 3, .to = 24, .scale = {1.2, 1.9}},
     }},
    {.name = "burn",
     .title = "Lightning Clearing",
     .at = {-980, -860},
     .features = {
         {.species = "burntspruce", .count = 6, .from = 9, .to = 24, .scale = {0.6, 1.1}},
         {.species = "fireweed", .count = 420, .from = 4, .to = 26, .scale = {0.8, 1.2}},
     }},
    {.name = "tarn",
     .title = "Cloudmirror",
     .at = {-213, -1459},
     .features = {
         {.species = "cottongrass", .count = 420, .from = 5, .to = 27, .scale = {1, 1.6}},
         {.species = "granite", .count = 6, .from = 9, .to = 24, .scale = {1.2, 2.4}},
     }},
    {.name = "pass",
     .title = "Greyback Pass",
     .at = {520, -1500},
     .features = {
         {.species = "granite", .count = 2, .from = 6, .to = 7, .scale = {3.4, 3.8}, .is_fixed = true},
         {.species = "scree", .count = 18, .from = 8, .to = 24, .scale = {0.8, 1.6}},
     }},
    {.name = "stones",
     .title = "The Waiting Stones",
     .at = {1330, -374},
     .features = {
         {.species = "standingstone", .count = 11, .from = 12.5, .to = 14.5, .scale = {0.8, 1.5}, .is_fixed = true},
         {.species = "heather", .count = 240, .from = 4, .to = 24, .scale = {0.9, 1.4}},
     }},
    {.name = "hag",
     .title = "Hagwater",
     .at = {1580, -987},
     .features = {
         {.species = "deadoak", .count = 7, .from = 12, .to = 25, .scale = {0.7, 1.1}},
         {.species = "obsidian", .count = 34, .from = 6, .to = 28, .scale = {0.5, 1.5}},
     }},
    {.name = "causeway",
     .title = "Candle Causeway",
     .at = {402, 1000},
     .features = {
         {.species = "bulrush", .count = 300, .from = 5, .to = 24, .scale = {1.2, 1.8}},
         {.species = "marigold", .count = 260, .from = 4, .to = 24, .scale = {0.9, 1.4}},
     }},
    {.name = "beach",
     .title = "Saltwind Strand",
     .at = {-632, 1672},
     .features = {
         {.species = "shells", .count = 60, .from = 4, .to = 26, .scale = {0.9, 1.6}},
         {.species = "seaholly", .count = 90, .from = 6, .to = 26, .scale = {0.9, 1.4}},
     }},
    {.name = "cove",
     .title = "Driftwood Cove",
     .at = {1176, 1488},
     .features = {
         {.species = "driftwood", .count = 44, .from = 5, .to = 19, .scale = {1.8, 4.2}},
         {.species = "basalt", .count = 5, .from = 14, .to = 26, .scale = {1, 1.8}},
     }},
    {.name = "steps",
     .title = "Sunward Steps",
     .at = {1264, 937},
     .features = {
         {.species = "limestone", .count = 16, .from = 8, .to = 26, .scale = {0.9, 2.2}},
         {.species = "lavender", .count = 320, .from = 5, .to = 25, .scale = {0.9, 1.3}},
     }},
    {.name = "glade",
     .title = "Ember Glade",
     .at = {600, -800},
     .features = {
         {.species = "redmaple", .count = 9, .from = 15, .to = 17, .scale = {1, 1.25}, .is_fixed = true},
         {.species = "leaflitter", .count = 260, .from = 3, .to = 22, .scale = {1, 1.8}},
     }},
    {.name = "down",
     .title = "Lupin Down",
     .at = {-560, 800},
     .features = {
         {.species = "lupin", .count = 640, .from = 4, .to = 28, .scale = {0.8, 1.2}},
     }},
    {.name = "fallen",
     .title = "The Fallen Giant",
     .at = {-1800, -20},
     .features = {
         {.species = "hollowlog", .count = 1, .shape = Shape::behind, .from = 8, .scale = {4.2, 4.2}, .is_fixed = true},
         {.species = "royalfern", .count = 46, .from = 5, .to = 22, .scale = {0.7, 1.1}},
     }},
    {.name = "throne",
     .title = "The Moss Throne",
     .at = {-1790, -835},
     .features = {
         {.species = "rootfan", .count = 1, .shape = Shape::behind, .from = 8, .scale = {3.4, 3.4}, .is_fixed = true},
         {.species = "mossrock", .count = 12, .from = 6, .to = 20, .scale = {0.5, 1.3}},
     }},
    {.name = "ring",
     .title = "Toadstool Ring",
     .at = {-1270, -290},
     .features = {
         {.species = "flyagaric", .count = 44, .from = 8.5, .to = 9.5, .scale = {1.6, 3.2}, .is_fixed = true},
     }},
    {.name = "tumble",
     .title = "The Tumbledown",
     .at = {-600, -1610},
     .features = {
         {.species = "granite", .count = 34, .from = 2, .to = 26, .scale = {0.8, 3}},
     }},
    {.name = "widow",
     .title = "Widow Rock",
     .at = {-1430, -1310},
     .features = {
         {.species = "granite", .count = 1, .shape = Shape::behind, .from = 8, .scale = {5.5, 5.5}, .is_fixed = true},
         {.species = "scree", .count = 26, .from = 7, .to = 20, .scale = {0.7, 1.5}},
     }},
    {.name = "vein",
     .title = "The White Vein",
     .at = {1240, -1720},
     .features = {
         {.species = "quartzvein", .count = 24, .from = 1, .to = 20, .scale = {0.7, 2.4}},
     }},
    {.name = "teeth",
     .title = "The Black Teeth",
     .at = {1740, -1380},
     .features = {
         {.species = "obsidian", .count = 46, .from = 2, .to = 20, .scale = {1, 3.6}},
     }},
    {.name = "rowan",
     .title = "The Lonely Rowan",
     .at = {1400, 280},
     .features = {
         {.species = "rowan", .count = 1, .shape = Shape::behind, .from = 8, .scale = {1.7, 1.7}, .is_fixed = true},
         {.species = "bellheather", .count = 420, .from = 4, .to = 26, .scale = {0.9, 1.4}},
     }},
    {.name = "olive",
     .title = "The Thousand-Year Olive",
     .at = {1410, 1010},
     .features = {
         {.species = "olive", .count = 1, .shape = Shape::behind, .from = 8, .scale = {1.9, 1.9}, .is_fixed = true},
         {.species = "rockrose", .count = 22, .from = 9, .to = 24, .scale = {0.5, 0.9}},
     }},
    {.name = "crown",
     .title = "Chalk Crown",
     .at = {-640, 1040},
     .features = {
         {.species = "chalk", .count = 13, .from = 10, .to = 12, .scale = {0.9, 1.8}, .is_fixed = true},
     }},
    {.name = "pipes",
     .title = "The Organ Pipes",
     .at = {806, 1686},
     .features = {
         {.species = "basalt", .count = 40, .from = 1, .to = 11, .scale = {1, 2.8}},
     }},
    {.name = "beeches",
     .title = "The Seven Beeches",
     .at = {-1640, 1150},
     .features = {
         {.species = "beech", .count = 7, .from = 12, .to = 14, .scale = {1.2, 1.35}, .is_fixed = true},
     }},
    {.name = "embers",
     .title = "Red Hollow",
     .at = {260, -560},
     .features = {
         {.species = "redmaple", .count = 5, .from = 6, .to = 20, .scale = {0.9, 1.4}},
         {.species = "swordfern", .count = 90, .from = 4, .to = 24, .scale = {0.7, 1.1}},
     }},
    {.name = "birches",
     .title = "White Birches",
     .at = {-230, -330},
     .features = {
         {.species = "birch", .count = 12, .from = 9, .to = 18, .scale = {0.9, 1.15}},
         {.species = "bracken", .count = 140, .from = 3, .to = 26, .scale = {0.7, 1.1}},
     }},
};

namespace {

constexpr double feature_reach = 32;                       // metres from the middle that features may cover
constexpr double toward_camera = std::numbers::sqrt2 / 2;  // along x and along z, in the view at the start

}  // namespace

const Place& placeNamed(std::string_view name) { return *std::ranges::find(places, name, &Place::name); }

double clearingAt(double x, double z) {
  double most = 0;
  for (const Place& place : places) {
    const double dx = x - place.at[0], dz = z - place.at[1];
    const double distance = std::hypot(dx, dz);
    if (distance > 52) continue;
    const double toward = std::max(0.0, (dx + dz) * toward_camera);
    most = std::max(most, smooth(31, 17, distance - toward * 0.35 + 5 * noise(x / 9, z / 9, 41)));
  }
  return most;
}

bool hidesPlace(const Spot2& place, double x, double z, double height) {
  const double dx = x - place[0], dz = z - place[1];
  const double toward = (dx + dz) * toward_camera, aside = std::abs(dx - dz) * toward_camera;
  return (toward > 0 && toward < height * 1.4 && aside < height * 0.35 + 2) || std::hypot(dx, dz) < 3;
}

std::vector<const Place*> placesNear(const Spot2& corner, double size) {
  std::vector<const Place*> found;
  for (const Place& place : places) {
    const auto isNear = [&](size_t axis) {
      return place.at[axis] > corner[axis] - feature_reach && place.at[axis] < corner[axis] + size + feature_reach;
    };
    if (isNear(0) && isNear(1)) found.push_back(&place);
  }
  return found;
}

}  // namespace game
