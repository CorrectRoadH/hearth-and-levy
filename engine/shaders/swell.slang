// The two cameras share spectral waves. The footprint is the number
// of world metres covered by one pixel at the water surface.
#pragma once
static const float2 WIND = float2(0.8, 0.6);
static const float2x2 WAVE_TURN = float2x2(0.82, 0.57, -0.57, 0.82); // of the second tile against the first
static const float2x2 FINE_TURN = float2x2(0.28, -0.96, 0.96, 0.28); // of its small copy, which makes the finest ripples
static const float FINE = 3.3; // how much smaller that is

struct Ripples {
  float2 slope;
  float hidden; // variance of the slopes that no tile shows
};

// How strong the wind is over a spot. Gusts wander over open water as darker, rougher patches, and
// between them it lies almost smooth.
float windAt(float2 p) {
  let drift = p - WIND * view.time * 1.1;
  let broad = waves.SampleLevel(linearRepeat, float3(drift / 97.0, 2), 2.0).y;
  let fine = waves.SampleLevel(linearRepeat, float3(drift.yx / 41.0 + 0.3, 2), 1.0).x;
  return 0.25 + 0.55 * broad + 0.35 * fine;
}

// One tile of waves: slope, height, and square of the slope. Far zoom reads its smaller copies.
float4 waveTile(float2 p, uint layer, float smaller, float footprint) {
  let metres = WAVE_TILES[layer] / smaller;
  let lod = max(0.0, log2(float(WAVE_TEXELS) * footprint / metres));
  return waves.SampleLevel(linearRepeat, float3(p / metres, layer), lod);
}

// `wind` is world.ripple times windAt(), which hardly changes from one pixel to the next.
Ripples swellAt(float2 p, float depth, float wind, float footprint, float2 wake) {
  // Long waves die out first where it gets shallow. Ripples gather on the crests.
  let long = waveTile(p, 0u, 1.0, footprint);
  let short = waveTile(mul(p, WAVE_TURN), 1u, 1.0, footprint);
  let fine = waveTile(mul(p, FINE_TURN), 1u, FINE, footprint);
  let crest = clamp(0.75 + 0.9 * long.b, 0.35, 1.5);
  let strength = wind * float3(smoothstep(0.0, 0.9, depth), smoothstep(0.0, 0.2, depth), 0.85 * crest * smoothstep(0.0, 0.1, depth));
  let unseen = max(float3(0.0), float3(long.a - dot(long.xy, long.xy), short.a - dot(short.xy, short.xy), fine.a - dot(fine.xy, fine.xy)));
  // Small waves ride on those of the wake and break up the light on them.
  let slope = long.xy * strength.x + mul(WAVE_TURN, short.xy) * strength.y + mul(FINE_TURN, fine.xy) * strength.z + wake;
  return Ripples(slope, dot(unseen, strength * strength) + 0.12 * dot(wake, wake));
}
