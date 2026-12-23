// Lets ray tracing hardware find what a ray hits: the real triangles of every plant and of the ground.
// Leaves are cut out of their triangles by the hardware too, so no hit has to be looked at twice. Where it
// cannot do that, the same outlines are read here.
// Expects rays.slang.
#pragma once

[[vk::binding(6)]] RaytracingAccelerationStructure scene;
[[vk::binding(8)]] StructuredBuffer<RayThing> things;
[vk::constant_id(1)] const bool LOOK_AT_LEAVES = false;

struct Hit {
  float distance; // negative on a miss
  uint triangle;
  uint source; // the number of a thing, or GROUND_HIT
};

static const Hit MISS = Hit(-1.0, 0, 0);
static const float SELF_SKIP = 0.03; // metres. Pictures of plants are not quite as exact as their triangles

float3 unpackDirection(uint bits) {
  let p = float2(int2(int(bits << 16) >> 16, int(bits) >> 16)) / 32767.0;
  var n = float3(p, 1.0 - abs(p.x) - abs(p.y));
  let fold = max(-n.z, 0.0);
  n.xy -= select(n.xy >= 0.0, float2(fold), float2(-fold));
  return normalize(n);
}

Matter matterAt(Hit hit, float3 p) {
  if (hit.source == GROUND_HIT) { return groundMatter(p.xz); }
  let thing = things[hit.source];
  let triangle = ((RayTriangle*)thing.triangles)[hit.triangle];
  let colour = float3((uint3(triangle.colour) >> uint3(0, 8, 16)) & 255) / 255.0;
  if (triangle.colour >> 24 == 0) { return Matter(colour * colour, float3(0.0)); }
  let n = unpackDirection(triangle.normal);
  let turned = float3(thing.cosine * n.x + thing.sine * n.z, n.y, thing.cosine * n.z - thing.sine * n.x);
  return Matter(colour * colour, turned);
}

uint spread(uint bits) {
  var x = (bits | (bits << 8)) & 0x00ff00ffu;
  x = (x | (x << 4)) & 0x0f0f0f0fu;
  x = (x | (x << 2)) & 0x33333333u;
  return (x | (x << 1)) & 0x55555555u;
}

// The number of the smaller triangle at a place, along the same curve as in src/world/outline.cpp.
uint smallerTriangle(float2 place, uint level) {
  let side = 1u << level;
  let scaled = saturate(place) * float(side);
  var u = min(uint(scaled.x), side - 1);
  var v = min(uint(scaled.y), side - 1);
  let part = scaled - float2(u, v);
  let sum = u + v;
  if (sum >= side) { u -= sum - side + 1; }
  var w = ~(u + v);
  if (part.x + part.y >= 1.0 && sum < side - 1) { w -= 1; }
  let low = ~(u ^ w) & (side - 1);
  let both = (u ^ v) & low;
  var f = both;
  f ^= f >> 1;
  f ^= f >> 2;
  f ^= f >> 4;
  f ^= f >> 8;
  let high = ((f ^ u) & ~low & (side - 1)) | both;
  return spread(low) | (spread(high) << 1);
}

bool isFilled(uint thing, uint triangle, float2 place) {
  let cuts = (uint*)things[thing].cuts;
  let cut = cuts[triangle];
  if (cut >= CUT_NOTHING) { return cut == CUT_NOTHING; }
  let bit = (cut >> 4) * 8 + smallerTriangle(place, cut & 15);
  return ((cuts[bit >> 5] >> (bit & 31)) & 1) != 0;
}

Hit traceRay(float3 origin, float3 along, float limit, bool anyHit) {
  let ray = RayDesc(origin, SELF_SKIP, along, max(limit, SELF_SKIP)); // a ray must not end before it starts
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
  query.TraceRayInline(scene, anyHit ? RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH : RAY_FLAG_NONE, 0xff, ray);
  if (LOOK_AT_LEAVES) {
    while (query.Proceed()) {
      if (isFilled(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
        query.CommitNonOpaqueTriangleHit();
      }
    }
  } else {
    query.Proceed();
  }
  if (query.CommittedStatus() != COMMITTED_TRIANGLE_HIT) { return MISS; }
  return Hit(query.CommittedRayT(), query.CommittedPrimitiveIndex(), query.CommittedInstanceID());
}
