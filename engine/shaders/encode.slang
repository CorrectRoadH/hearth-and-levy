// Turns one heading of a card into tiles.
//
// Every tile starts with one surface that fits all its texels as well as possible. The texel that is
// described worst then founds a surface of its own, everybody moves to the surface that suits them
// best, and so on, until all are described well or eight surfaces are taken.
//
// One group of threads works on one tile, first with a thread for every texel. To fit the surfaces,
// eight threads per surface sum up one row of texels each, and one thread per surface joins the rows.
#include "tile.slang"

[[vk::binding(0)]] ConstantBuffer<CardJob> card;
[[vk::binding(1)]] Texture2D<float4> fineColour; // both have two by two samples per texel
[[vk::binding(2)]] Texture2D<float4> fineSurface;
[[vk::binding(3)]] RWStructuredBuffer<uint> directory;
[[vk::binding(4)]] RWStructuredBuffer<uint> tiles; // the number of words taken, then the words

static const uint TEXELS = 64u;
static const int ROUNDS = 2; // of moving and fitting after every new surface

// The size of an error that counts as one: texels of depth, part of a normal, share of full colour.
static const float DEPTH_ERROR = 3.3;
static const float NORMAL_ERROR = 0.15;
static const float COLOUR_ERROR = 0.1;
static const float WRONG_KIND = 16.0; // leaf instead of wood
static const float GOOD_ENOUGH = 4.0; // sum of squared errors

struct Texel { float coverage; float depth; float2 normal; float3 colour; float leaf; };

// Sums over some texels of a surface: first plain values, then how they vary together.
struct Sums {
  float count, leaf, depth;
  float2 middle, normal;
  float3 colour;
};
struct Spread {
  float3 places; // sums of squares xx, yy and xy
  float2 depth, normalX, normalY;
  float3 square, mixed; // of the colours: rr, gg, bb and rg, rb, gb
};

groupshared Texel texels[TEXELS];
groupshared uint owner[TEXELS];
groupshared Surface surfaces[MAX_SURFACES];
groupshared Sums rowSums[TEXELS];      // by surface and row, later the means by surface
groupshared Spread rowSpreads[TEXELS]; // by surface and row
groupshared float3 lines[MAX_SURFACES];
groupshared float2 rowReaches[TEXELS];
groupshared uint worstError, worstTexel, filled, place;

// Colour is averaged by coverage. Depth and normal cannot be averaged across the edge of a leaf,
// so the front-most sample speaks for them.
Texel loadTexel(uint2 corner) {
  var colour = float3(0.0);
  var covered = 0.0;
  var front = float4(0.0);
  for (var i = 0u; i < 4u; i++) {
    let sample = corner + uint2(i & 1u, i >> 1u);
    let c = fineColour[sample];
    if (c.a == 0.0) { continue; }
    let s = fineSurface[sample];
    if (covered == 0.0 || heightOf(s) > heightOf(front)) { front = s; }
    colour += c.rgb * c.rgb;
    covered += 1.0;
  }
  let e = front.rg * 2.0 - 1.0;
  let q = float2(e.x + e.y, e.x - e.y) * 0.5;
  let normal = q * rsqrt(dot(q, q) + pow(1.0 - abs(q.x) - abs(q.y), 2.0));
  let leaf = float(uint(front.a * 255.0 + 0.5) & 1u);
  return Texel(covered * 0.25, (heightOf(front) * 2.0 - 1.0) * card.depthRadius, normal, sqrt(colour / max(covered, 1.0)), leaf);
}

// 15 bits of depth and one leaf bit share two channels, see capture.slang.
float heightOf(float4 surface) {
  let bits = uint(surface.b * 255.0 + 0.5) * 256u + uint(surface.a * 255.0 + 0.5);
  return float(bits >> 1u) / 32767.0;
}

float3 placeOf(uint texel) { return placeInTile(uint2(texel % TILE, texel / TILE)); }

// The point between the two colours of a surface that comes closest to a texel.
float blendOf(Texel t, Surface s) {
  let range = s.bright - s.dark;
  return clamp(dot(t.colour - s.dark, range) / max(dot(range, range), 1e-6), 0.0, 1.0);
}

float errorOf(Texel t, float3 place, Surface s) {
  let depth = (t.depth - dot(place, s.depth)) / DEPTH_ERROR;
  let normal = (t.normal - float2(dot(place, s.normalX), dot(place, s.normalY))) / NORMAL_ERROR;
  let colour = (t.colour - lerp(s.dark, s.bright, blendOf(t, s))) / COLOUR_ERROR;
  return min(depth * depth, 100.0) + dot(normal, normal) + dot(colour, colour) + WRONG_KIND * abs(t.leaf - s.leaf);
}

// A texel moves to the surface that describes it best. Returns the error that remains.
float assign(uint i, uint count) {
  let texel = texels[i];
  if (texel.coverage == 0.0) { return 0.0; }
  let place = placeOf(i);
  var least = 1e9;
  var best = 0u;
  for (var k = 0u; k < count; k++) {
    let error = errorOf(texel, place, surfaces[k]);
    if (error < least) { least = error; best = k; }
  }
  owner[i] = best;
  return least;
}

// Slopes of the straight line through the values of a surface's texels, by least squares.
// `spread` holds the sums of squares xx, yy and xy. The last term keeps narrow surfaces steady.
float2 slopes(float2 sums, float3 spread, float steadiness) {
  let a = spread.x + steadiness;
  let b = spread.y + steadiness;
  return float2(b * sums.x - spread.z * sums.y, a * sums.y - spread.z * sums.x) / (a * b - spread.z * spread.z);
}

bool belongs(uint i, uint k) { return texels[i].coverage != 0.0 && owner[i] == k; }

// All threads of the group take part. Everyone has to have chosen a surface before.
void fit(uint thread, uint count) {
  let k = thread / TILE; // eight threads look after a surface
  let row = thread % TILE;
  if (k < count) {
    Sums part = {};
    for (var i = row * TILE; i < (row + 1u) * TILE; i++) {
      if (!belongs(i, k)) { continue; }
      let texel = texels[i];
      part.count += 1.0;
      part.leaf += texel.leaf;
      part.depth += texel.depth;
      part.middle += placeOf(i).yz;
      part.normal += texel.normal;
      part.colour += texel.colour;
    }
    rowSums[thread] = part;
  }
  GroupMemoryBarrierWithGroupSync();
  if (k < count && row == 0u) {
    var mean = rowSums[thread];
    for (var r = 1u; r < TILE; r++) {
      let part = rowSums[thread + r];
      mean.count += part.count;
      mean.leaf += part.leaf;
      mean.depth += part.depth;
      mean.middle += part.middle;
      mean.normal += part.normal;
      mean.colour += part.colour;
    }
    let share = 1.0 / max(mean.count, 1.0);
    mean.leaf *= share;
    mean.depth *= share;
    mean.middle *= share;
    mean.normal *= share;
    mean.colour *= share;
    rowSums[thread] = mean;
  }
  GroupMemoryBarrierWithGroupSync();
  if (k < count) {
    let mean = rowSums[k * TILE];
    Spread part = {};
    for (var i = row * TILE; i < (row + 1u) * TILE; i++) {
      if (!belongs(i, k)) { continue; }
      let texel = texels[i];
      let away = placeOf(i).yz - mean.middle;
      let tone = texel.colour - mean.colour;
      part.places += float3(away * away, away.x * away.y);
      part.depth += away * (texel.depth - mean.depth);
      part.normalX += away * (texel.normal.x - mean.normal.x);
      part.normalY += away * (texel.normal.y - mean.normal.y);
      part.square += tone * tone;
      part.mixed += tone.xxy * tone.yzz;
    }
    rowSpreads[thread] = part;
  }
  GroupMemoryBarrierWithGroupSync();
  if (k < count && row == 0u) {
    let mean = rowSums[thread];
    var all = rowSpreads[thread];
    for (var r = 1u; r < TILE; r++) {
      let part = rowSpreads[thread + r];
      all.places += part.places;
      all.depth += part.depth;
      all.normalX += part.normalX;
      all.normalY += part.normalY;
      all.square += part.square;
      all.mixed += part.mixed;
    }
    // The line through the cloud of colours. Below comes how far they reach along it.
    let hues = float3x3(
      float3(all.square.x, all.mixed.x, all.mixed.y), float3(all.mixed.x, all.square.y, all.mixed.z),
      float3(all.mixed.y, all.mixed.z, all.square.z)
    );
    var line = float3(0.5, 0.7, 0.5);
    for (var i = 0; i < 6; i++) { line = normalize(mul(line, hues) + line * 1e-5); }
    lines[k] = line;
    if (mean.count > 0.0) {
      let depth = clamp(slopes(all.depth, all.places, 0.5), float2(-STEEPEST_DEPTH), float2(STEEPEST_DEPTH));
      let normalX = clamp(slopes(all.normalX, all.places, 4.5), float2(-STRONGEST_BEND), float2(STRONGEST_BEND));
      let normalY = clamp(slopes(all.normalY, all.places, 4.5), float2(-STRONGEST_BEND), float2(STRONGEST_BEND));
      surfaces[k].depth = float3(mean.depth - dot(depth, mean.middle), depth);
      surfaces[k].leaf = round(mean.leaf);
      surfaces[k].normalX = float3(mean.normal.x - dot(normalX, mean.middle), normalX);
      surfaces[k].normalY = float3(mean.normal.y - dot(normalY, mean.middle), normalY);
    }
  }
  GroupMemoryBarrierWithGroupSync();
  if (k < count) {
    let colour = rowSums[k * TILE].colour;
    var reach = float2(0.0);
    for (var i = row * TILE; i < (row + 1u) * TILE; i++) {
      if (!belongs(i, k)) { continue; }
      let along = dot(texels[i].colour - colour, lines[k]);
      reach = float2(min(reach.x, along), max(reach.y, along));
    }
    rowReaches[thread] = reach;
  }
  GroupMemoryBarrierWithGroupSync();
  if (k < count && row == 0u && rowSums[thread].count > 0.0) {
    var reach = rowReaches[thread];
    for (var r = 1u; r < TILE; r++) {
      let part = rowReaches[thread + r];
      reach = float2(min(reach.x, part.x), max(reach.y, part.y));
    }
    let colour = rowSums[thread].colour;
    surfaces[k].dark = clamp(colour + lines[k] * reach.x, float3(0.0), float3(1.0));
    surfaces[k].bright = clamp(colour + lines[k] * reach.y, float3(0.0), float3(1.0));
  }
  GroupMemoryBarrierWithGroupSync();
}

// entry: encodeMain compute
[shader("compute")]
[numthreads(64, 1, 1)]
void encodeMain(uint3 group : SV_GroupID, uint thread : SV_GroupIndex) {
  let id = uint2(group.x, group.y + card.firstRow);
  let texel = loadTexel((id * TILE + uint2(thread % TILE, thread / TILE)) * 2u);
  texels[thread] = texel;
  owner[thread] = 0u;
  if (thread == 0u) { filled = 0u; }
  GroupMemoryBarrierWithGroupSync();
  if (texel.coverage > 0.0) { InterlockedOr(filled, 1u); }
  GroupMemoryBarrierWithGroupSync();
  if (filled == 0u) { return; } // the directory starts out as zeros

  var count = 1u;
  fit(thread, count);
  while (true) {
    if (thread == 0u) { worstError = 0u; worstTexel = TEXELS; }
    GroupMemoryBarrierWithGroupSync();
    // Positive numbers keep their order when their bits are read as whole ones.
    let error = asuint(assign(thread, count));
    InterlockedMax(worstError, error);
    GroupMemoryBarrierWithGroupSync();
    if (error == worstError) { InterlockedMin(worstTexel, thread); }
    GroupMemoryBarrierWithGroupSync();
    if (asfloat(worstError) < GOOD_ENOUGH || count == MAX_SURFACES) { break; }
    if (thread == worstTexel) {
      surfaces[count] = Surface(
        float3(texel.depth, 0.0, 0.0), texel.leaf,
        float3(texel.normal.x, 0.0, 0.0), float3(texel.normal.y, 0.0, 0.0), texel.colour, texel.colour
      );
    }
    count++;
    GroupMemoryBarrierWithGroupSync();
    for (var round = 0; round < ROUNDS; round++) {
      assign(thread, count);
      GroupMemoryBarrierWithGroupSync();
      fit(thread, count);
    }
  }

  if (thread == 0u) {
    uint first;
    InterlockedAdd(tiles[0], TEXEL_WORDS + count * SURFACE_WORDS, first);
    directory[(card.heading * card.tiles.y + id.y) * card.tiles.x + id.x] = card.directoryWords + first;
    place = 1u + first;
  }
  GroupMemoryBarrierWithGroupSync();
  if (thread < TEXEL_WORDS) {
    var bits = 0u;
    for (var b = 0u; b < 4u; b++) {
      let i = thread * 4u + b;
      let t = texels[i];
      if (t.coverage == 0.0) { continue; }
      bits |= packTexel(TexelCode(t.coverage, blendOf(t, surfaces[owner[i]]), owner[i])) << (b * 8u);
    }
    tiles[place + thread] = bits;
  }
  if (thread < count) {
    let words = packSurface(surfaces[thread], card.depthRadius);
    for (var w = 0u; w < SURFACE_WORDS; w++) { tiles[place + TEXEL_WORDS + thread * SURFACE_WORDS + w] = words[w]; }
  }
}
