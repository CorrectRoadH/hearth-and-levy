// Configure the standalone engine with -DISO_PATH_TESTS=ON and run ctest -C Release.
// Uses the public engine API. No game fixtures, window or asset loading.
#include <iso/iso.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using Pixels = std::vector<uint8_t>;
constexpr int width = 320, height = 180;
void check(bool ok, const char* why) {
  if (!ok) throw std::runtime_error(why);
}
void ok(iso_result result) {
  if (result != ISO_OK) throw std::runtime_error(iso_last_error());
}

void ground(iso_engine* game) {
  const uint8_t soil[]{143, 126, 94, 255}, flat[]{128, 128, 255, 255};
  const iso_soil surface{{soil, 1, 1, 0}, {flat, 1, 1, 0}};
  iso_world_desc world = ISO_INIT(iso_world_desc);
  world.soils = &surface;
  world.soil_count = 1;
  ok(iso_world_create(game, &world));
  constexpr int count = ISO_CHUNK_TEXELS * ISO_CHUNK_TEXELS;
  std::vector<float> heights(2 * count);
  std::vector<uint8_t> shares(8 * count);
  for (int i = 0; i < count; ++i) shares[i * 4] = 255;
  std::vector<iso_chunk> chunks;
  for (int j = -4; j < 4; ++j)
    for (int i = -4; i < 4; ++i) chunks.push_back({i, j, heights.data(), shares.data()});
  ok(iso_window_show(game, -4, -4, chunks.data(), uint32_t(chunks.size())));
}

struct Chart {
  std::vector<iso_crowd_vertex> vertices;
  std::vector<uint32_t> indices;
  std::vector<iso_crowd_piece> pieces;
  std::vector<iso_crowd_instance> people;

  // Face the isometric camera. One metre occupies exactly 100 pixels.
  void panel(float x, float half, float depth, std::array<float, 3> rgb, float metal, iso_finish finish) {
    constexpr float rise = .577350269f, run = .81649658f;
    uint32_t part = ISO_CROWD_JOINTS + uint32_t(pieces.size());
    uint32_t offset = uint32_t(vertices.size());
    for (auto [u, v] : {std::pair{-half, -.71f}, {half, -.71f}, {half, .71f}, {-half, .71f}})
      vertices.push_back({{u, v * run, -v * rise}, {0, rise, run}, {rgb[0], rgb[1], rgb[2]}, metal,
                          part, .61f - .3f * metal, finish});
    for (uint32_t k : {0, 1, 2, 2, 3, 0}) indices.push_back(offset + k);
    pieces.push_back({{1, 0, 0, x, 0, 1, 0, 2 + rise * depth, 0, 0, 1, run * depth}, {1, 1, 1}, part});
  }

  Pixels render(iso_engine* engine, int spp, int debug = 0, int repeat = 1,
                const iso_perspective* camera = nullptr, const iso_lantern* lamp = nullptr,
                float elevation = .61f) const {
    iso_crowd mesh = ISO_INIT(iso_crowd);
    mesh.geometry_id = people.empty() ? 1 : 2;
    mesh.instances = people.data();
    mesh.count = uint32_t(people.size());
    mesh.vertex_stride = sizeof(iso_crowd_vertex);
    mesh.vertices = vertices.data();
    mesh.indices = indices.data();
    mesh.vertex_count = uint32_t(vertices.size());
    mesh.index_count = uint32_t(indices.size());
    mesh.pieces = pieces.data();
    mesh.piece_count = uint32_t(pieces.size());
    mesh.path_samples = spp;
    iso_frame picture = ISO_INIT(iso_frame);
    picture.camera.target[1] = 2;
    picture.camera.view_height = 1.8f;
    picture.sun_elevation = elevation;
    picture.lamps = lamp;
    picture.lamp_count = lamp ? 1 : 0;
    picture.sun_azimuth = -2.42f;
    picture.crowd = &mesh;
    picture.debug_view = debug;
    picture.perspective = camera;
    for (int n = 0; n < repeat; ++n) ok(iso_render(engine, &picture, nullptr));
    Pixels pixels(width * height * 4);
    ok(iso_read_pixels(engine, pixels.data(), pixels.size()));
    return pixels;
  }
};

double error(const Pixels& a, const Pixels& b, int first = 35, int last = 285) {
  double loss = 0;
  for (int y = 35; y < 145; ++y)
    for (int x = first; x < last; ++x)
      for (int c = 0; c < 3; ++c) {
        int i = 4 * (y * width + x) + c;
        int delta = int(a[i]) - int(b[i]);
        loss += delta * delta;
      }
  return std::sqrt(loss / (110 * (last - first) * 3));
}

void test(iso_engine* engine) {
  ground(engine);
  Chart chart;
  chart.panel(-.9f, .45f, 0, {.62f, .51f, .33f}, 0, ISO_SMOOTH);
  chart.panel(0, .45f, 0, {.02f, .11f, .36f}, 0, ISO_WOVEN);
  chart.panel(.9f, .45f, 0, {.52f, .57f, .62f}, .92f, ISO_BRUSHED);
  chart.panel(-.4f, .018f, .62f, {.73f, .09f, .024f}, 0, ISO_SMOOTH);
  const auto two = chart.render(engine, 2, 0, 32);
  const auto one = chart.render(engine, 1);
  const auto reference = chart.render(engine, 64);
  const double low = error(one, reference), typical = error(two, reference);
  std::printf("RGB error against 64 spp, 1 spp %.2f, 2 spp %.2f\n", low, typical);
  // RGB8 RMS on a fixed chart. The old display-colour filter gives 9.28 and
  // 4.35 levels here. Leave margin for different Vulkan implementations.
  check(low < 6 && typical < 3.5, "excessive radiance noise");
  const auto depth = chart.render(engine, 2, 6);
  const auto centre = [&](int x) { return depth[(90 * width + x) * 4]; };
  check(centre(120) > centre(130) + 8 && centre(130) > 20 && centre(0) < 3,
        "depth must preserve the near sliver and background");
  check(two[4 * (90 * width + 80)] > two[4 * (90 * width + 170)] + 15, "lost material contrast");
  // Return a narrow foreground mesh to its starting pose in a single
  // frame. Its former location must immediately match the clean background.
  chart.pieces.back().transform[3] = .27f;
  const auto moved = chart.render(engine, 2);
  chart.pieces.back().transform[3] = -.4f;
  const auto returned = chart.render(engine, 2);
  const auto meanChange = error(moved, returned, 185, 189);
  const auto residue = error(returned, two, 185, 189);
  std::printf("Moving sliver, change %.2f, residue %.2f\n", meanChange, residue);
  check(meanChange > 18 && residue < 1, "trailing image after disocclusion");
  const auto restored = chart.render(engine, 2);
  check(error(restored, two) < 1, "stationary lighting is unstable");

  // Face the material chart head-on. The lower third also intersects the
  // terrain. Upwards and downwards rays have no isometric depth available.
  iso_perspective lens{{0, 2, 2.4}, 3.14159265f, 0, 1.19f};
  const auto eye = chart.render(engine, 2, 0, 1, &lens);
  const auto eyeReference = chart.render(engine, 32, 0, 1, &lens);
  const auto eyeDepth = chart.render(engine, 2, 6, 1, &lens);
  const auto depthAt = [&](int x, int y) { return eyeDepth[4 * (y * width + x)]; };
  std::printf("Perspective RMS %.2f, depth sky %d, centre %d, soil %d\n", error(eye, eyeReference),
              depthAt(160, 9), depthAt(160, 90), depthAt(160, 175));
  check(depthAt(160, 9) < 3 && depthAt(160, 90) > 110 && depthAt(160, 175) > 60 &&
            depthAt(160, 90) > depthAt(160, 175), "perspective cannot distinguish sky, mesh and terrain");
  check(error(eye, eyeReference) < 12, "noisy perspective lighting");
  // Aim a light across a narrow piece at the left-hand swatch. Only
  // secondary visibility changes between the two shadow measurements.
  iso_lantern lamp{{-.25f, 2.716f, 1.012f}, .12f, {5.f, 1.25f, .15f}};
  auto street = chart;
  street.pieces.back().transform[3] = -.572f;
  std::array<uint8_t, 4> panes{3, 3, 3, ISO_PRIMARY};
  lens.piece_visibility = panes.data();
  const auto dark = street.render(engine, 8, 0, 1, &lens, nullptr, -.3f);
  const auto light = street.render(engine, 8, 0, 1, &lens, &lamp, -.3f);
  panes.back() = ISO_PRIMARY | ISO_INDIRECT;
  const auto shaded = street.render(engine, 8, 0, 1, &lens, &lamp, -.3f);
  constexpr int target = 4 * (90 * width + 110);
  std::printf("Fixture red, night %d, lit %d, in shadow %d\n", dark[target], light[target], shaded[target]);
  check(light[target] > dark[target] + 30 && light[target] > light[target + 2] + 18,
        "lamp missing from perspective lighting");
  check(shaded[target] + 20 < light[target], "a fixture shines through an opaque surface");
  panes[0] = ISO_PRIMARY | ISO_FOREGROUND;
  panes.back() = ISO_INDIRECT;
  const auto hands = street.render(engine, 8, 0, 1, &lens, &lamp, -.3f);
  panes.back() = ISO_PRIMARY | ISO_FOREGROUND;
  const auto gloves = street.render(engine, 8, 0, 1, &lens, &lamp, -.3f);
  panes.back() = ISO_PRIMARY | ISO_INDIRECT;
  const auto outside = street.render(engine, 8, 0, 1, &lens, &lamp, -.3f);
  check(hands[target] > shaded[target] + 20, "world silhouette shadowed the eye-level rig");
  check(gloves[target] + 20 < hands[target], "missing self-shadow on the eye-level rig");
  check(outside[target] + 20 < hands[target], "scenery did not shade the eye-level rig");
  lens.piece_visibility = nullptr;
  // A resident and the view arms use opposite masks. Isolate the centre
  // panel, first as a rigid item, then as a posed joint with an empty slot
  // before it. A primary hit must disappear and return on the very next draw.
  const auto centreDepth = [&](const Chart& objects) {
    return objects.render(engine, 2, 6, 1, &lens)[4 * (90 * width + 160)];
  };
  std::array<uint8_t, 4> parts{3, ISO_INDIRECT, 3, 3};
  lens.piece_visibility = parts.data();
  check(centreDepth(chart) < 10, "shadow-only equipment is visible to the eye");
  // Cover the hidden panel with a deformed patch. Moving only its upper
  // edge has to change both depth and radiance on the very next draw.
  std::array<iso_deformed_vertex, 4> posed{};
  for (uint32_t i = 0; i < posed.size(); ++i) {
    const auto& source = chart.vertices[4 + i];
    auto& v = posed[i];
    v.source = 4 + i;
    std::copy_n(source.position, 3, v.position);
    std::copy_n(source.normal, 3, v.normal);
    v.position[1] += 2;
  }
  iso_deformed_mesh patch{posed.data(), 4, chart.indices.data(), 6};
  lens.foreground = &patch;
  check(centreDepth(chart) == depthAt(160, 90), "missing posed surface");
  const auto rest = chart.render(engine, 2, 0, 1, &lens);
  posed[2].position[2] += 1.1f;
  posed[3].position[2] += 1.1f;
  check(centreDepth(chart) > depthAt(160, 90) + 5, "deformed vertices kept old positions");
  const auto bent = chart.render(engine, 2, 0, 1, &lens);
  check(error(rest, bent, 120, 200) > 3, "deformation absent from shading");
  lens.foreground = nullptr;
  check(centreDepth(chart) < 10, "deformed surface survived release");
  parts[1] = ISO_PRIMARY;
  check(centreDepth(chart) == depthAt(160, 90), "primary-only grip is missing");
  auto articulated = chart;
  for (auto& v : articulated.vertices) if (v.joint == ISO_CROWD_JOINTS + 1) v.joint = 6;
  articulated.people.resize(2);
  std::copy_n(articulated.pieces[1].transform, 12, articulated.people[1].joints[6]);
  articulated.pieces.erase(articulated.pieces.begin() + 1);
  std::array<uint8_t, 2> bodies{ISO_PRIMARY, ISO_INDIRECT};
  lens.piece_visibility = nullptr;
  lens.instance_visibility = bodies.data();
  check(centreDepth(articulated) < 10, "shadow-only body seen from inside");
  bodies[1] = ISO_PRIMARY;
  check(centreDepth(articulated) == depthAt(160, 90), "missing view arm");
  lens.instance_visibility = nullptr;
  lens.yaw = .37f;
  const auto away = chart.render(engine, 2, 6, 1, &lens);
  check(away[4 * (90 * width + 160)] < 3, "perspective yaw did not turn away from the chart");
  lens.pitch = -.48f;
  const auto below = chart.render(engine, 2, 6, 1, &lens);
  check(below[4 * (90 * width + 160)] > 65, "downward perspective ray missed the ground");
  const auto immediate = chart.render(engine, 2, 6);
  check(error(immediate, depth) < 1, "overhead depth was stale on the first frame back");
  const auto overhead = chart.render(engine, 2, 0, 32);
  check(error(overhead, two) < 1, "perspective frame contaminated overhead history");

  iso_frame invalid = ISO_INIT(iso_frame);
  invalid.camera.view_height = 3;
  invalid.lamp_count = 1;
  check(iso_render(engine, &invalid, nullptr) == ISO_ERROR_ARGUMENT, "missing lamp array accepted");
  invalid.lamps = &lamp;
  invalid.lamp_count = ISO_MAX_LAMPS + 1;
  check(iso_render(engine, &invalid, nullptr) == ISO_ERROR_ARGUMENT, "unbounded lamp array accepted");
  invalid.lamp_count = 1;
  lamp.radius = std::numeric_limits<float>::quiet_NaN();
  check(iso_render(engine, &invalid, nullptr) == ISO_ERROR_ARGUMENT, "invalid radius accepted");
  invalid.perspective = &lens;
  invalid.size = offsetof(iso_frame, perspective);
  ok(iso_render(engine, &invalid, nullptr));  // Pre-perspective callers have no suffix.
}
}  // namespace

int main(int argc, char** argv) {
  try {
    iso_engine_desc d = ISO_INIT(iso_engine_desc);
    d.width = width;
    d.height = height;
    if (argc > 1 && std::string_view(argv[1]) == "--validate") d.flags = ISO_ENGINE_VALIDATE;
    d.log = [](void*, iso_log_level level, const char* text) {
      if (level != ISO_LOG_INFO) std::fprintf(stderr, "%s\n", text);
    };
    iso_engine* raw = nullptr;
    const auto result = iso_engine_create(&d, &raw);
    if (result == ISO_ERROR_DEVICE && !d.flags) return 77;
    ok(result);
    std::unique_ptr<iso_engine, decltype(&iso_engine_destroy)> engine(raw, iso_engine_destroy);
    iso_engine_info device = ISO_INIT(iso_engine_info);
    ok(iso_engine_get_info(raw, &device));
    if (!device.hardware_rays) return 77;
    std::printf("%s\n", device.device);
    test(raw);
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Path quality check failed: %s\n", e.what());
    return 1;
  }
}
