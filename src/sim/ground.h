// What lies on the land and changes: snow, and the ways that feet have trodden.
#pragma once
#include <cstdint>
#include <vector>
#include "sim/map.h"

namespace sim {

constexpr int kDeepSnow = 1000;         // to the knee
constexpr int kWellWorn = 25600;        // bare earth

struct Ground {
    std::vector<uint16_t> snow;         // per tile, 0..kDeepSnow
    std::vector<uint16_t> worn;         // per tile, 0..65535
    Ground() : snow(static_cast<size_t>(Map::N) * Map::N), worn(snow.size()) {}
};

}  // namespace sim
