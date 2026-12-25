// Gaussian splats that go with a skeleton. Locks of clay give fur and hair their shape; over them lies a coat of single hairs, each a small
// soft ellipsoid of colour with a place, a direction and bones of its own. From afar they melt into a bloom along the edge of a fur,
// from close by light gets caught in them. They come in no order, so the first so many of them are a thinner coat of the same thing.
#pragma once
#include <vector>
#include "engine/sculpt.h"

namespace game {

// Hairs for whatever grows some on this skin. A hair is told as a vertex: pos its middle, normal[3] how long it is, along its direction,
// strand x how thick, y which one, z how solid.
std::vector<engine::SkinVertex> growFuzz(const engine::Skin& s, uint32_t seed);

constexpr float kHairLong = 0.060f, kHairThick = 0.0080f;      // what the largest number in those bytes stands for; mirrored in fuzz.vert
// The share of a coat that is drawn, by the pixels one unit takes up; mirrored in fuzz.vert, where the hairs left make up for the others.
inline float fuzzShare(float pixels) { return glm::clamp(pixels * 0.0031f, 0.07f, 1.0f); }

}  // namespace game
