// The bare land as the physics sees it, without anything that stands on it.
#pragma once
#include "sim/map.h"
#include "sim/physics.h"

namespace sim {

struct BareLand final : Scenery {
    const Map& map;
    explicit BareLand(const Map& m) : map(m) {}
    Fixed height(Vec2 p) const override { return map.height(p); }
    Fixed size() const override { return Map::N; }
    void around(const Body&, Fixed, std::vector<Obstacle>&) const override {}
};

}  // namespace sim
