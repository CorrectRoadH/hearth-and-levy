#pragma once

namespace battle::rts {
// Half of the navigable world in metres. The renderer keeps a moving
// terrain window around the camera, with wooded hills beyond this edge.
inline constexpr float edge = 256.f;
} // namespace battle::rts
