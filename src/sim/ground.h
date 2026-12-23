// What lies on the land and changes: snow, the ways that feet have trodden, fire and what it leaves.
#pragma once
#include <cstdint>
#include <vector>
#include "sim/map.h"

namespace sim {

constexpr int kDeepSnow = 1000;         // to the knee
constexpr int kAshes = 750;             // two and a half days
constexpr int kWellWorn = 25600;        // bare earth

struct Ground {
    std::vector<uint16_t> snow;         // per tile, 0..kDeepSnow
    std::vector<uint16_t> worn;         // per tile, 0..65535
    std::vector<uint8_t> fire;          // per tile, seconds it will still burn
    std::vector<uint16_t> ash;          // per tile, seconds until it is green again
    Ground() : snow(static_cast<size_t>(Map::N) * Map::N), worn(snow.size()), fire(snow.size()), ash(snow.size()) {}
};

}  // namespace sim
