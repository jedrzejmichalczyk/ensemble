// The ground one can walk on, as the eye sees it: plain turf, and finer, rougher earth wherever people have dug.
#pragma once
#include <vector>
#include "game/crags.h"
#include "sim/world.h"

namespace game {

float landAt(const sim::World& w, glm::vec2 p);                         // how high it lies, down to the bottom of open pits
float turned(const sim::World& w, sim::Tile t);                         // how much earth was moved at the corners of this tile, at most: 0 for wild ground

class Soil {
public:
    static constexpr int kSpan = 16, kAcross = sim::Map::N / kSpan;     // the valley is made of squares, so that a ditch costs a few of them and not all
    explicit Soil(const sim::Map& map) : crags_(map), dug_(static_cast<size_t>(sim::Map::N + 1) * (sim::Map::N + 1)), pits_(static_cast<size_t>(sim::Map::N) * sim::Map::N) {}

    void rock(std::vector<GroundVertex>& out) const;                    // which never changes
    void build(const sim::World& w, int field, std::vector<GroundVertex>& out) const;
    std::vector<int> changed(const sim::World& w);                      // fields that are no longer what they were at the last call
    bool sunk = false;                                                  // ... and whether that had to do with the height of the land itself

private:
    Crags crags_;
    std::vector<int16_t> dug_;
    std::vector<uint8_t> pits_;
};

}  // namespace game
