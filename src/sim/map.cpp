// The land itself: what every kind of it has in common. How each is shaped is in land_*.cpp.
#include "sim/map.h"
#include <algorithm>

namespace sim {

Fixed Map::height(Vec2 p) const {
    const Fixed x = clamp(p.x, 0, Fixed(N) - 0.01_fx), y = clamp(p.y, 0, Fixed(N) - 0.01_fx);
    const int xi = x.floor(), yi = y.floor();
    const Fixed fx = x - xi, fy = y - yi;
    return lerp(lerp(vertex(xi, yi), vertex(xi + 1, yi), fx),
                lerp(vertex(xi, yi + 1), vertex(xi + 1, yi + 1), fx), fy);
}

void Map::generate(uint64_t seed64, Land land, int far, Shape shape) {
    kind = land;
    north = far;
    for (bool good = false; !good; seed64 = seed64 * 6364136223846793005ULL + 1442695040888963407ULL) {
        const auto seed = static_cast<uint32_t>(seed64 ^ (seed64 >> 32));
        Rng rng(seed64);
        height_.assign(static_cast<size_t>(N + 1) * (N + 1), 0);
        solid_.assign(static_cast<size_t>(N) * N, 0);
        forest.assign(static_cast<size_t>(N) * N, 0);
        caves.clear();
        holes.clear();
        ways.clear();
        good = land == Land::Crossing ? crossing(seed, rng) : valley(seed, rng, shape);
    }
    wild_ = height_;
}

// Once the heights are set: where can one walk? Everything that cannot be reached from the first camp belongs to
// the mountain. Returns how many tiles are left.
size_t Map::close() {
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const Fixed slope = max(abs(vertex(x, y) - vertex(x + 1, y + 1)), abs(vertex(x + 1, y) - vertex(x, y + 1)));
            const bool border = x < 5 || y < 5 || x >= N - 5 || y >= N - 5;
            solid_[static_cast<size_t>(idx({x, y}))] = border || height(Tile{x, y}) < kWadeDepth || slope > 1.15_fx;
        }
    std::vector<uint8_t> seen(solid_.size(), 0);
    std::vector<Tile> open{start[1]};
    seen[static_cast<size_t>(idx(start[1]))] = 1;
    size_t reached = 0;
    while (!open.empty()) {
        const Tile t = open.back();
        open.pop_back();
        ++reached;
        for (const Tile d : {Tile{1, 0}, Tile{-1, 0}, Tile{0, 1}, Tile{0, -1}}) {
            const Tile n{t.x + d.x, t.y + d.y};
            if (!passableGround(n) || seen[static_cast<size_t>(idx(n))]) continue;
            seen[static_cast<size_t>(idx(n))] = 1;
            open.push_back(n);
        }
    }
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (const auto i = static_cast<size_t>(idx({x, y})); !seen[i] && height(Tile{x, y}) > 0_fx) solid_[i] = 1;
    // A cave whose floor is broken ground is no cave.
    std::erase_if(caves, [&](Tile c) {
        for (int y = -1; y <= 2; ++y)
            for (int x = -1; x <= 2; ++x)
                if (const Tile t{c.x + x, c.y + y}; !passableGround(t) || height(t) < 0.15_fx) return true;
        return false;
    });
    return reached;
}

bool Map::whole() const {
    const size_t tiles = static_cast<size_t>(N) * N, corners = static_cast<size_t>(N + 1) * (N + 1);
    return height_.size() == corners && wild_.size() == corners && solid_.size() == tiles && forest.size() == tiles && std::all_of(std::begin(start), std::end(start), inside) && std::all_of(caves.begin(), caves.end(), inside);
}

uint64_t Map::fingerprint() const {
    uint64_t h = 1469598103934665603ULL;
    for (Fixed v : wild_) h = (h ^ static_cast<uint64_t>(v.raw)) * 1099511628211ULL;
    for (uint8_t v : solid_) h = (h ^ v) * 1099511628211ULL;
    return h;
}

}  // namespace sim
