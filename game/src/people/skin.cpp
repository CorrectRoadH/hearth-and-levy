#include "skin.hpp"
#include "view_arms.hpp"
#include <stdexcept>

namespace battle::people {
namespace {
// Same wrist section as tools/art/people/grasp.py, in metres.
// The right hand is reflected by its palm transform.
constexpr V centre = gripWrist(0);
constexpr V palmDirection{0, .31930879f, .94765073f};
const V elbowCentre = centre - palmDirection * forearmLength;
struct Zone {
  float start, width;
};
constexpr Zone wrist{-.029f, .072f}, elbow{forearmLength - .101f, .202f};

V rotate(V v, V axis, float sine, float cosine) {
  return v * cosine + axis.cross(v) * sine + axis * (axis.dot(v) * (1 - cosine));
}

// Only points near a crease need an angle per vertex. Beyond the
// transition band use the same transform for the entire section.
struct Bend {
  Basis before, after;
  V pivot, axis, gradient;
  float angle;
  Bend(Basis palm, V joint, V direction) : before(palm) {
    pivot = palm.at(joint);
    const auto from = palm.dir(palmDirection).unit(), to = direction.unit() * -1.f;
    const auto cross = from.cross(to);
    const float sine = std::sqrt(cross.dot(cross)), cosine = std::clamp(from.dot(to), -1.f, 1.f);
    axis = cross.unit();
    angle = std::atan2(sine, cosine);
    const float scale = std::sqrt(palm.x.dot(palm.x));
    gradient = from * (-1.f / scale);
    after = {rotate(palm.x, axis, sine, cosine), rotate(palm.y, axis, sine, cosine),
             rotate(palm.z, axis, sine, cosine)};
    after.p = pivot - after.dir(joint);
  }
  void apply(V &p, V &n, float weight, float slope) const {
    const auto &frame = weight == 1 ? after : before;
    p = frame.at(p);
    n = frame.dir(n);
    if (slope > 0) {
      auto radius = p - pivot;
      const float a = angle * weight;
      const float s = std::sin(a), c = std::cos(a);
      // The rotation varies along the arm. Its derivative is a rank-one
      // shear. Apply its inverse transpose to the normal at the crease.
      const auto tangent = axis.cross(radius) * (angle * slope);
      n = n - gradient * (n.dot(tangent) / std::max(.12f, 1 + gradient.dot(tangent)));
      p = pivot + rotate(radius, axis, s, c);
      n = rotate(n, axis, s, c);
    }
  }
};
} // namespace
WristSkin::WristSkin(const Assets &art) {
  if (!art.has("grasp"))
    return;
  const auto joint = art.id("grasp");
  const auto &vertices = art.mesh.vertices;
  uint32_t first = 0;
  while (first < vertices.size() && vertices[first].joint != joint)
    ++first;
  for (auto i = first; i < vertices.size() && vertices[i].joint == joint; ++i) {
    const auto &v = vertices[i];
    const V p{v.position[0], v.position[1], v.position[2]};
    const V normal{v.normal[0], v.normal[1], v.normal[2]};
    const float distance = (centre - p).dot(palmDirection);
    const bool above = distance > .115f;
    const auto band = above ? elbow : wrist;
    const float u = std::clamp((distance - band.start) / band.width, 0.f, 1.f);
    // Match both base bodies. Preserve the bore, the length of each
    // bone and the circumference at the wrist on the shared grip.
    const float t = std::clamp((distance - .034f) / .217f, 0.f, 1.f);
    const float factor = 1.f - .14f * t * t * (3 - 2 * t);
    const float derivative = -.14f * 6 * t * (1 - t) / .217f;
    const auto radial = p - centre + palmDirection * distance;
    const auto thin = p + radial * (factor - 1.f);
    const auto axial = palmDirection * normal.dot(palmDirection);
    const auto thinNormal =
        axial + ((normal - axial) + palmDirection * (derivative * normal.dot(radial))) * (1.f / factor);
    rest.push_back(
        {{p, thin}, {normal, thinNormal}, u * u * (3 - 2 * u), 6 * u * (1 - u) / band.width, i, above});
  }
  if (rest.empty())
    throw std::runtime_error("Missing grip surface");
  // Reuse both index ranges for a two-handed action. The position stream
  // changes each frame, while topology and material lookups stay constant.
  const auto count = uint32_t(rest.size());
  for (auto i : art.mesh.indices)
    if (i >= first && i - first < count)
      triangles.push_back(i - first);
  const size_t one = triangles.size();
  if (!one || one % 3)
    throw std::runtime_error("Incomplete grip triangles");
  triangles.reserve(2 * one);
  for (size_t i = 0; i < one; ++i)
    triangles.push_back(triangles[i] + count);
  posed.reserve(2 * count);
}

void WristSkin::bend(Basis palm, Basis forearm, Basis upper, bool slender) {
  if (posed.size() >= 2 * rest.size())
    throw std::logic_error("Missing or duplicate first-person wrist");
  const Bend hand(palm, centre, forearm.y);
  const Bend arm(hand.after, elbowCentre, upper.y);
  for (const auto &v : rest) {
    auto p = v.p[slender], n = v.n[slender];
    (v.elbow ? arm : hand).apply(p, n, v.weight, v.slope);
    n = n.unit();
    posed.push_back({{p.x, p.y, p.z}, {n.x, n.y, n.z}, v.source});
  }
}
const iso_deformed_mesh *WristSkin::mesh() {
  if (posed.empty())
    return nullptr;
  const auto hands = posed.size() / rest.size();
  view = {posed.data(), uint32_t(posed.size()), triangles.data(), uint32_t(hands * (triangles.size() / 2))};
  return &view;
}
} // namespace battle::people
