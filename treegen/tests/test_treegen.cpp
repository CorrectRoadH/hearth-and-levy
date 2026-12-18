// Grows plants anew and compares every corner and texel with what the JavaScript version made.
//   test_treegen [folder] [name...]     all files of the folder unless names are given. The usual folder is
//                                       tests/golden, see tools/golden.mjs
//   test_treegen [folder] maps-*        those that start with maps-
// The files that start with shape- or farshape- hold only the shapes of trees, those with maps- or far- the pictures. `bark:` or `leaf:` before such a name
// looks at that picture alone.
// A number after each name says how far the two are apart. Only tiny differences are fine: both round sines in
// their last digit in their own way.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "plant.hpp"
#include "plants/atlas.hpp"
#include "trees/condition.hpp"
#include "trees/native_leaf.hpp"
#include "trees/pictures.hpp"

using namespace treegen;

namespace {

class File {
 public:
  explicit File(const std::filesystem::path& path) : bytes_(std::filesystem::file_size(path)) {
    std::ifstream(path, std::ios::binary).read(bytes_.data(), std::streamsize(bytes_.size()));
  }
  template <typename T>
  const T* take(size_t count) {
    const char* start = bytes_.data() + at_;
    at_ += count * sizeof(T);
    if (at_ > bytes_.size()) throw std::runtime_error("The file is cut off");
    return reinterpret_cast<const T*>(start);
  }
  uint32_t next() { return *take<uint32_t>(1); }
  std::string text() {
    const uint32_t length = next();
    return {take<char>((length + 3) / 4 * 4), length};
  }

 private:
  std::vector<char> bytes_;
  size_t at_ = 0;
};

// What was wrong with one file, in words.
struct Report {
  bool is_wrong = false;
  std::string text;
  void add(bool wrong, const char* format, auto... values) {
    char line[200];
    if constexpr (sizeof...(values)) std::snprintf(line, sizeof line, format, values...);
    else std::snprintf(line, sizeof line, "%s", format);
    text += line;
    is_wrong |= wrong;
  }
};

// The largest difference between two lists, and how many numbers are further apart than `allowed`.
void compare(Report& report, const char* what, const std::vector<float>& mine, const float* theirs, double allowed) {
  double worst = 0;
  size_t wrong = 0, first = 0;
  for (size_t i = 0; i < mine.size(); i++) {
    const double apart = std::abs(double(mine[i]) - theirs[i]);
    if (!(apart <= allowed) && !wrong++) first = i;
    worst = std::max(worst, apart);
  }
  if (wrong) report.add(true, "  %s: %zu of %zu off, first at %zu: %g instead of %g, worst by %g\n", what, wrong, mine.size(), first, mine[first], theirs[first], worst);
  else if (worst > 0) report.add(false, "  %s: within %.1g\n", what, worst);
}

void compare(Report& report, const Mesh& mesh, File& file) {
  const uint32_t corners = file.next(), indices = file.next();
  const float* positions = file.take<float>(corners * 3);
  const float* normals = file.take<float>(corners * 3);
  const float* colours = file.take<float>(corners * 3);
  const float* uvs = file.take<float>(corners * 2);
  const uint32_t* index = file.take<uint32_t>(indices);
  if (mesh.corners() != corners || mesh.index.size() != indices) {
    report.add(true, "  %zu corners and %zu indices instead of %u and %u\n", mesh.corners(), mesh.index.size(), corners, indices);
    return;
  }
  compare(report, "positions", mesh.positions, positions, 1e-4);
  compare(report, "normals", mesh.normals, normals, 1e-2);
  compare(report, "colours", mesh.colours, colours, 1e-3);
  compare(report, "uvs", mesh.uvs, uvs, 1e-5);
  size_t wrong = 0;
  for (uint32_t i = 0; i < indices; i++) wrong += mesh.index[i] != index[i];
  if (wrong) report.add(true, "  %zu indices off\n", wrong);
}

// The same for a file that holds only some of the corners and triangles.
void compareSome(Report& report, const Mesh& mesh, File& file) {
  const uint32_t corners = file.next(), indices = file.next(), step = file.next();
  const size_t count = (corners + step - 1) / step, faces = (indices / 3 + step - 1) / step;
  const float *positions = file.take<float>(count * 3), *normals = file.take<float>(count * 3);
  const float *colours = file.take<float>(count * 3), *uvs = file.take<float>(count * 2);
  const uint32_t* index = file.take<uint32_t>(faces * 3);
  if (mesh.corners() != corners || mesh.index.size() != indices) {
    report.add(true, "  %zu corners and %zu indices instead of %u and %u\n", mesh.corners(), mesh.index.size(), corners, indices);
    return;
  }
  const auto some = [&](const auto& list, size_t parts, size_t number) {
    std::vector<float> chosen(number * parts);
    for (size_t i = 0; i < chosen.size(); i++) chosen[i] = float(list[i / parts * step * parts + i % parts]);
    return chosen;
  };
  compare(report, "positions", some(mesh.positions, 3, count), positions, 1e-4);
  compare(report, "normals", some(mesh.normals, 3, count), normals, 1e-2);
  compare(report, "colours", some(mesh.colours, 3, count), colours, 1e-3);
  compare(report, "uvs", some(mesh.uvs, 2, count), uvs, 1e-5);
  size_t wrong = 0;
  for (size_t i = 0; i < faces * 3; i++) wrong += mesh.index[i / 3 * step * 3 + i % 3] != index[i];
  if (wrong) report.add(true, "  %zu indices off\n", wrong);
}

void compare(Report& report, const char* what, const Picture& mine, File& file) {
  const uint32_t size = file.next(), levels = file.next();
  if (!size) return;
  if (uint32_t(mine.size) != size) {
    report.add(true, "  %s is %d wide instead of %u\n", what, mine.size, size);
    for (uint32_t level = 0; level < levels; level++) file.take<uint8_t>(size_t(size >> level) * (size >> level) * 4);
    return;
  }
  for (uint32_t level = 0; level < levels; level++) {
    const size_t count = size_t(size >> level) * (size >> level) * 4;
    const uint8_t* theirs = file.take<uint8_t>(count);
    if (level && mine.smaller.size() < level) {
      report.add(true, "  %s lacks level %u\n", what, level);
      continue;
    }
    const auto& texels = level ? mine.smaller[level - 1] : mine.texels;
    int worst = 0;
    size_t off = 0, first = 0;
    double sum = 0;
    for (size_t i = 0; i < count; i++) {
      const int apart = std::abs(int(texels[i]) - theirs[i]);
      if (apart > 2 && !off++) first = i;
      worst = std::max(worst, apart);
      sum += apart;
    }
    const bool is_wrong = off > count / 1000;
    if (is_wrong || (worst > 2 && !level))
      report.add(is_wrong, "  %s, level %u: mean off by %.3f, worst by %d, %zu of %zu by more than 2, first at x %zu y %zu channel %zu: %d instead of %d\n",
                 what, level, sum / double(count), worst, off, count, first / 4 % (size >> level), first / 4 / (size >> level), first % 4, texels[first], theirs[first]);
  }
}

// Calls `set(name, number)` or `set(name, word)` for each line of settings.
void readSettings(const std::string& settings, auto&& set) {
  for (size_t at = 0; at < settings.size();) {
    const size_t end = std::min(settings.find('\n', at), settings.size());
    const std::string line = settings.substr(at, end - at);
    const size_t split = line.find('=');
    const std::string name = line.substr(0, split), value = line.substr(split + 1);
    if (value.starts_with('\'')) set(name, std::string_view(value).substr(1));
    else set(name, std::stod(value));
    at = end + 1;
  }
}

void compare(Report& report, const Maps& maps, File& file) {
  compare(report, "albedo", maps.albedo, file);
  compare(report, "normal", maps.normal, file);
  compare(report, "orm", maps.orm, file);
}

Recipe readRecipe(const std::string& settings) {
  const size_t at = settings.find("species='") + 9;
  Recipe recipe = recipeOf(settings.substr(at, settings.find('\n', at) - at));
  readSettings(settings, [&](const std::string& name, auto value) {
    if (name == "species" || (name == "barkResolution" && !recipe.asset.empty())) return;
    if (name == "barkResolution" && isCard(recipe.species)) return;
    change(recipe, name, value);
  });
  return recipe;
}

// `only` is bark, leaf or empty.
Report check(const std::filesystem::path& path, std::string_view only) {
  File file(path);
  Report report;
  const std::string kind = file.text(), settings = file.text();
  if (kind == "maps") {
    const Recipe p = weathered(readRecipe(settings));
    for (const std::string_view part : {"bark", "leaf"}) {
      if (!only.empty() && part != only) {
        Report skipped;
        compare(skipped, Maps{}, file);
        continue;
      }
      Canvas canvas{int(p.resolution)};
      if (part == "bark") paintBark(canvas, p);
      else {
        paintTreeLeaves(canvas, p);
        if (isTreeMesh(p)) paintFlowerSurface(canvas, p, p.shape);
        if (const NativeLeaf* own = nativeLeaf(p)) paintLeafPanels(canvas, *own, Colour(p.leaf).toSrgb());
      }
      report.add(false, " %s:\n", part.data());
      const size_t before = report.text.size();
      compare(report, finishMaps(std::move(canvas), part == "bark" ? Surface::bark : Surface::leaf, plantKind(p.species).empty()), file);
      if (report.text.size() == before) report.text.resize(before - part.size() - 3);
    }
  } else if (kind == "shape") {
    Recipe recipe = readRecipe(settings);
    recipe.resolution = 0;
    const Plant tree = growTree(recipe);
    for (int i = 0; i < 2; i++) {
      report.add(false, i ? " leaves:\n" : " wood:\n");
      compareSome(report, tree[size_t(i)].mesh, file);
    }
  } else if (kind == "plant") {
    const Plant plant = grow(readRecipe(settings));
    const uint32_t parts = file.next();
    if (parts != plant.size()) report.add(true, "  %zu parts instead of %u\n", plant.size(), parts);
    for (uint32_t i = 0; i < parts && i < plant.size(); i++) {
      if ((file.next() != 0) != plant[i].is_leaf) report.add(true, "  part %u is%s a leaf\n", i, plant[i].is_leaf ? " not" : "");
      report.add(false, " part %u:\n", i);
      const size_t before = report.text.size();
      compare(report, plant[i].mesh, file);
      if (plant[i].mesh.corners() == 0) break;
      compare(report, plant[i].maps, file);
      if (report.text.size() == before) report.text.resize(before - 9);
    }
  } else {
    const size_t at = settings.find("preset='") + 8;
    Ground ground = groundOf(settings.substr(at, settings.find('\n', at) - at));
    readSettings(settings, [&](const std::string& name, auto value) {
      if constexpr (std::is_same_v<decltype(value), double>) {
        if (name == "seed") ground.seed = value;
        if (name == "size") ground.size = value;
        if (name == "height") ground.height = value;
        if (name == "width") ground.width = value;
        if (name == "density") ground.density = value;
        if (name == "bend") ground.bend = value;
        if (name == "patchiness") ground.patchiness = value;
        if (name == "dryness") ground.dryness = value;
      } else {
        if (name == "quality") ground.quality = value;
        if (name == "soil") ground.soil = value;
        if (name == "green") ground.green = value;
        if (name == "tips") ground.tips = value;
      }
    });
    if (kind == "grass") {
      compare(report, growGrass(ground, false), file);
    } else {
      compare(report, paintGround(ground, 256), file);
    }
  }
  return report;
}

}  // namespace

int main(int count, char** words) {
  std::filesystem::path folder = std::filesystem::path(__FILE__).parent_path() / "golden";
  int first = 1;
  if (count > 1 && std::filesystem::is_directory(words[1])) folder = words[first++];
  std::vector<std::pair<std::filesystem::path, std::string_view>> files;
  const auto addAll = [&](std::string_view start, std::string_view only) {
    for (const auto& entry : std::filesystem::directory_iterator(folder))
      if (entry.path().extension() == ".bin" && entry.path().filename().u8string().starts_with(std::u8string(start.begin(), start.end())))
        files.emplace_back(entry.path(), only);
  };
  for (int i = first; i < count; i++) {
    std::string_view name = words[i], only;
    if (name.starts_with("bark:") || name.starts_with("leaf:")) {
      only = name.substr(0, 4);
      name.remove_prefix(5);
    }
    if (name.ends_with('*')) addAll(name.substr(0, name.size() - 1), only);
    else files.emplace_back(folder / (std::string(name) + ".bin"), only);
  }
  if (files.empty()) addAll({}, {});
  int right = 0, wrong = 0;
  for (const auto& [path, only] : files) {
    Report report;
    try {
      report = check(path, only);
    } catch (const std::exception& error) {
      report.add(true, "  %s\n", error.what());
    }
    (report.is_wrong ? wrong : right)++;
    std::printf("%s %s\n%s", report.is_wrong ? "WRONG" : "ok   ", reinterpret_cast<const char*>(path.stem().u8string().c_str()), report.text.c_str());
    std::fflush(stdout);
  }
  std::printf("%d right, %d wrong\n", right, wrong);
  return wrong != 0;
}
