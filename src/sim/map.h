#pragma once
#include <cstdint>
#include <vector>
#include "sim/defs.h"

namespace sim {

struct Tile {
    int x = 0, y = 0;
    friend constexpr bool operator==(Tile, Tile) = default;
};
constexpr Vec2 center(Tile t) { return {Fixed(t.x) + 0.5_fx, Fixed(t.y) + 0.5_fx}; }
constexpr Tile tileOf(Vec2 p) { return {p.x.floor(), p.y.floor()}; }

// Water surface sits at height 0. People can wade a little way below it.
constexpr Fixed kWadeDepth = -0.34_fx;
constexpr Fixed kTreeLine = 5.2_fx;               // nothing to burn above it
constexpr Fixed kSnowLine = 7.4_fx;               // above it the snow never melts

constexpr int kOpen = 3;                          // from this land on there are no woods, no caves near the camp and no neighbours
constexpr int kShore = 62;                        // the last land: x + y along the edge of the sea

enum class Land : uint8_t {
    Valley,                                        // two tribes, one valley, lakes and mountains to live between
    Crossing                                       // a poor land and a good one, and a range of mountains in the middle
};

class Map {
public:
    static constexpr int N = 128;

    enum class Shape : uint8_t { Now, Before };    // Before: with three round lakes, as in the games of version 28, which do not say how their land looks
    void generate(uint64_t seed, Land land = Land::Valley, int north = 0, Shape shape = Shape::Now);
    Land kind = Land::Valley;
    int north = 0;                                 // which country of kNorth it lies in

    static bool inside(Tile t) { return t.x >= 0 && t.y >= 0 && t.x < N && t.y < N; }
    static int idx(Tile t) { return t.y * N + t.x; }

    Fixed vertex(int x, int y) const { return height_[static_cast<size_t>(y * (N + 1) + x)]; }
    Fixed height(Vec2 p) const;                    // bilinear
    Fixed height(Tile t) const { return height(center(t)); }
    bool passableGround(Tile t) const { return inside(t) && !solid_[static_cast<size_t>(idx(t))]; }
    bool water(Tile t) const { return height(t) < 0_fx; }

    Fixed wild(int x, int y) const { return wild_[static_cast<size_t>(y * (N + 1) + x)]; }                   // as it was before anybody dug
    void dig(int x, int y, Fixed by) { height_[static_cast<size_t>(y * (N + 1) + x)] = wild(x, y) + by; }    // World::moveEarth keeps the books

    uint64_t fingerprint() const;                  // of the land as it grew from the seed: it changes whenever the generator does

    std::vector<uint8_t> forest;                   // 0..255 tree density wish, per tile
    std::vector<Tile> caves;                       // where a cave opens at the foot of a cliff
    struct Hole { Vec2 shore, sea; };
    std::vector<Hole> holes;                       // the last land: where seals come up to breathe and to lie in the sun
    Tile start[3];                                 // per player; [0] is the middle of the land; in a crossing [2] is the good land
    std::vector<std::vector<Tile>> ways;           // a crossing: the high pass, then the gorge, each as places to walk to

    bool whole() const;                            // every tile is there

private:
    template <class A> friend void io(A& a, Map& v);   // save.cpp
    bool valley(uint32_t seed, Rng& rng, Shape shape);
    bool crossing(uint32_t seed, Rng& rng);
    size_t close();
    std::vector<Fixed> height_, wild_;
    std::vector<uint8_t> solid_;
};

}  // namespace sim
