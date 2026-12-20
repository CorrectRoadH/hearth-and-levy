// Common surface evaluation for raster terrain and primary hardware hits.
#pragma once

// Keep the same material grain as the camera moves through a tile or changes
// projection. A broad, continuous mask varies which orientation is exposed.
float soilHash(int2 cell) {
  var h = uint(cell.x) * 0x8da6b343u ^ uint(cell.y) * 0xd8163841u;
  h = (h ^ (h >> 15u)) * 0x7feb352du;
  return float(h ^ (h >> 16u)) * (1.0 / 4294967296.0);
}

float soilNoise(float2 p) {
  let i = int2(floor(p));
  let f = frac(p);
  let w = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(soilHash(i), soilHash(i + int2(1, 0)), w.x),
              lerp(soilHash(i + int2(0, 1)), soilHash(i + int2(1, 1)), w.x), w.y);
}

void terrainMaterial(float2 point, float pixelsPerMetre,
                     out float3 baseColour, out float3 surfaceNormal, out float roughness) {
  let lod = max(0.0, log2(GROUND_TEXELS / pixelsPerMetre) - 0.22);
  let uv = point / GROUND_METRES;
  let turned = float2(uv.x * 0.8 - uv.y * 0.6, uv.x * 0.6 + uv.y * 0.8);
  let patch = soilNoise(uv * 1.71);
  let drift = soilNoise(turned * 0.53);
  let amount = smoothstep(0.19, 0.81, 0.67 * patch + 0.33 * drift);
  // Two close physical scales. A pebble stays a pebble even at the edge
  // of a patch. Preserve the small-scale slopes instead of averaging them out.
  let a = uv + float2(drift, patch) * 0.064;
  let b = turned * 0.813 + float2(0.27, 0.71) + float2(patch, -drift) * 0.047;
  let lodB = max(0.0, lod - 0.3);
  var blend = groundBlend(point);
  var albedo = float3(0.0);
  var detail = float3(0.0, 0.0, 1e-5);
  var total = 0.0;
  var rough = 0.0;
  for (var layer = 0u; layer < GROUND_LAYERS; layer++) {
    let share = blend[layer];
    if (share < 0.01) { continue; }
    let ca = groundAlbedo.SampleLevel(linearRepeat, float3(a, layer), lod);
    let cb = groundAlbedo.SampleLevel(linearRepeat, float3(b, layer), lodB);
    let sa = groundDetail.SampleLevel(linearRepeat, float3(a, layer), lod);
    let sb = groundDetail.SampleLevel(linearRepeat, float3(b, layer), lodB);
    let t = saturate(amount + (cb.a - ca.a) * amount * (1.0 - amount) * 2.7);
    let colour = lerp(ca, cb, t);
    let weight = soilWeight(share, colour.a);
    let na = sa.xyz * 2.0 - 1.0;
    let nb = sb.xyz * 2.0 - 1.0;
    // Undo the UV rotation before mixing tangent-space normals.
    let back = float3(nb.x * 0.8 + nb.y * 0.6, nb.y * 0.8 - nb.x * 0.6, nb.z);
    albedo += colour.rgb * weight;
    detail += lerp(na, back, t) * weight;
    rough += lerp(sa.a, sb.a, t) * weight;
    total += weight;
  }
  let inv = 1.0 / max(total, 1e-5);
  let dryness = smoothstep(0.03, 0.23, groundHeight(point) - waterLevel(point));
  let weathering = (drift - 0.5) * 0.24 + (patch - 0.5) * 0.1;
  baseColour = albedo * (inv * lerp(0.51, 1.0, dryness) * (1.0 + weathering));
  roughness = lerp(0.56, clamp(rough * inv, 0.46, 0.95), dryness);
  // Texture U,V increase along world X,Z. Project the local relief onto the
  // terrain tangent so it follows a bank without leaning the whole slope.
  let n = groundNormal(point);
  let slope = float3(detail.x, 0.0, detail.y);
  surfaceNormal = normalize(n * detail.z + (slope - n * dot(n, slope)) * n.y);
}
