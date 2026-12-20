// Reads the height of the ground and of the water above it. Expects a texture named `heights`
// and a sampler named `linearRepeat`. Only the atlas wraps, not the land.
#pragma once
#include "shared.slang"

static const float REFRACTION = 1.333; // of water

float2 terrainUV(float2 p) {
  let halfTexel = 0.5 * CHUNK / float(CHUNK_TEXELS);
  return clamp(p, world.corner + halfTexel, world.corner + WINDOW - halfTexel) / WINDOW;
}

float groundHeight(float2 p) {
  return heights.SampleLevel(linearRepeat, terrainUV(p), 0.0).x;
}

// Every lake and stream has a height of its own. Far from water the level lies deep below ground.
float waterLevel(float2 p) {
  return heights.SampleLevel(linearRepeat, terrainUV(p), 0.0).y;
}

float3 groundNormal(float2 p) {
  let e = 0.5;
  let dx = groundHeight(p + float2(e, 0.0)) - groundHeight(p - float2(e, 0.0));
  let dz = groundHeight(p + float2(0.0, e)) - groundHeight(p - float2(0.0, e));
  return normalize(float3(-dx, 2.0 * e, -dz));
}
