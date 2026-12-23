#pragma once
#include <cstdint>
#include <vector>
#include "sim/fixed.h"

namespace sim {

struct Tile {
    int x = 0, y = 0;
    friend constexpr bool operator==(Tile, Tile) = default;
};
constexpr Vec2 center(Tile t) { return {Fixed(t.x) + 0.5_fx, Fixed(t.y) + 0.5_fx}; }
constexpr Tile tileOf(Vec2 p) { return {p.x.floor(), p.y.floor()}; }

// Water surface sits at height 0. People can wade a little way below it.
constexpr Fixed kWadeDepth = -0.34_fx;

class Map {
public:
    static constexpr int N = 128;

    void generate(uint64_t seed);

    static bool inside(Tile t) { return t.x >= 0 && t.y >= 0 && t.x < N && t.y < N; }
    static int idx(Tile t) { return t.y * N + t.x; }

    Fixed vertex(int x, int y) const { return height_[static_cast<size_t>(y * (N + 1) + x)]; }
    Fixed height(Vec2 p) const;                    // bilinear
    Fixed height(Tile t) const { return height(center(t)); }
    bool passableGround(Tile t) const { return inside(t) && !solid_[static_cast<size_t>(idx(t))]; }
    bool water(Tile t) const { return height(t) < 0_fx; }

    uint64_t fingerprint() const;                  // changes whenever the land does

    std::vector<uint8_t> forest;                   // 0..255 tree density wish, per tile
    std::vector<Tile> caves;                       // where a cave opens at the foot of a cliff
    Tile start[3];                                 // per player; [0] is the middle of the valley

private:
    bool attempt(uint64_t seed);
    std::vector<Fixed> height_;
    std::vector<uint8_t> solid_;
};

}  // namespace sim
