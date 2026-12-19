// Configure the standalone engine with -DISO_PATH_TESTS=ON and run ctest -C Release.
// Uses the public engine API. No game fixtures, window or asset loading.
#include <iso/iso.h>

#include <array>
#include <cmath>
#include <cstdio>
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

  Pixels render(iso_engine* engine, int spp, int debug = 0, int repeat = 1) const {
    iso_crowd mesh = ISO_INIT(iso_crowd);
    mesh.geometry_id = 1;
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
    picture.sun_elevation = .61f;
    picture.sun_azimuth = -2.42f;
    picture.crowd = &mesh;
    picture.debug_view = debug;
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
