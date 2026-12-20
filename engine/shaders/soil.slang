// Reads the ground layers.
#pragma once
#include "world.slang"

// The same height-weighted mixture for direct surfaces and bounce rays.
float soilWeight(float share, float relief) {
  let cover = 0.36 + 1.38 * relief;
  return share * (0.36 + 0.64 * share) * cover * cover;
}

// The share of every ground layer. They add up to about one.
Array<float, GROUND_LAYERS> groundBlend(float2 p) {
  let a = soil.SampleLevel(linearRepeat, float3(terrainUV(p), 0), 0.0);
  let b = soil.SampleLevel(linearRepeat, float3(terrainUV(p), 1), 0.0);
  return { a.x, a.y, a.z, a.w, b.x, b.y, b.z, b.w };
}
