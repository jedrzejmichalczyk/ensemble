#include "sim/map.h"

namespace sim {
namespace {

uint32_t hash(int x, int y, uint32_t seed) {
    uint32_t h = seed + static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

Fixed smooth(Fixed t) { return t * t * (Fixed(3) - t * 2); }

Fixed valueNoise(Vec2 p, uint32_t seed) {  // [0, 1)
    const int xi = p.x.floor(), yi = p.y.floor();
    const Fixed fx = smooth(p.x - xi), fy = smooth(p.y - yi);
    auto v = [&](int dx, int dy) { return Fixed::fromRaw(hash(xi + dx, yi + dy, seed) & 0xFFFF); };
    return lerp(lerp(v(0, 0), v(1, 0), fx), lerp(v(0, 1), v(1, 1), fx), fy);
}

Fixed fbm(Vec2 p, uint32_t seed, int octaves) {  // roughly [0, 1)
    Fixed sum, amp = 0.5_fx, total;
    for (int i = 0; i < octaves; ++i) {
        sum += valueNoise(p, seed + static_cast<uint32_t>(i) * 101u) * amp;
        total += amp;
        amp = amp * 0.5_fx;
        p = p * 2;
    }
    return sum / total;
}

// 1 at the centre, 0 at `radius` and beyond.
Fixed falloff(Vec2 p, Vec2 c, Fixed radius) {
    return smooth(clamp(Fixed(1) - distance(p, c) / radius, 0, 1));
}

}  // namespace

Fixed Map::height(Vec2 p) const {
    const Fixed x = clamp(p.x, 0, Fixed(N) - 0.01_fx), y = clamp(p.y, 0, Fixed(N) - 0.01_fx);
    const int xi = x.floor(), yi = y.floor();
    const Fixed fx = x - xi, fy = y - yi;
    return lerp(lerp(vertex(xi, yi), vertex(xi + 1, yi), fx),
                lerp(vertex(xi, yi + 1), vertex(xi + 1, yi + 1), fx), fy);
}

void Map::generate(uint64_t seed) {
    while (!attempt(seed)) seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
}

bool Map::attempt(uint64_t seed64) {
    const auto seed = static_cast<uint32_t>(seed64 ^ (seed64 >> 32));
    Rng rng(seed64);
    const size_t verts = static_cast<size_t>(N + 1) * (N + 1);
    height_.assign(verts, 0);
    solid_.assign(static_cast<size_t>(N) * N, 0);
    forest.assign(static_cast<size_t>(N) * N, 0);

    start[0] = {N / 2, N / 2};
    start[1] = {rng.range(27, 33), rng.range(56, 70)};
    start[2] = {N - 1 - start[1].x, N - 1 - start[1].y};

    // One big lake somewhere central, and a fishing pond within reach of each camp.
    struct Lake { Vec2 at; Fixed radius; };
    const Vec2 mid = center(start[0]) + Vec2{Fixed(rng.range(-8, 8)), Fixed(rng.range(-16, 16))};
    const int side = rng.range(0, 1) ? 1 : -1;
    const Vec2 pond{Fixed(rng.range(10, 13)), Fixed(side * rng.range(9, 12))};
    const Lake lakes[] = {{mid, 24}, {center(start[1]) + pond, 11}, {center(start[2]) - pond, 11}};

    for (int y = 0; y <= N; ++y)
        for (int x = 0; x <= N; ++x) {
            const Vec2 p{x, y};
            Fixed h = 0.35_fx + fbm(p * 0.045_fx, seed, 4) * 2.6_fx;
            for (int s = 1; s < 3; ++s) h = lerp(h, 1.1_fx, falloff(p, center(start[s]), 17));
            const Vec2 warped = p + Vec2{valueNoise(p * 0.16_fx, seed + 7) - 0.5_fx, valueNoise(p * 0.16_fx, seed + 8) - 0.5_fx} * 7;
            for (const Lake& l : lakes) h -= falloff(warped, l.at, l.radius) * 4;
            // A ring of mountains closes the valley, so the edge of the world has a reason to exist.
            const Fixed edge = min(min(Fixed(x), Fixed(N - x)), min(Fixed(y), Fixed(N - y)));
            const Fixed rim = clamp((8.5_fx - edge + valueNoise(p * 0.2_fx, seed + 9) * 3) / 7, 0, 1);
            h = lerp(h, 3.5_fx + fbm(p * 0.22_fx, seed + 10, 3) * 5, smooth(rim));
            height_[static_cast<size_t>(y * (N + 1) + x)] = max(h, -1.6_fx);
        }

    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const Tile t{x, y};
            const size_t i = static_cast<size_t>(idx(t));
            const Fixed h = height(t);
            const Fixed slope = max(abs(vertex(x, y) - vertex(x + 1, y + 1)), abs(vertex(x + 1, y) - vertex(x, y + 1)));
            const bool border = x < 5 || y < 5 || x >= N - 5 || y >= N - 5;
            solid_[i] = border || h < kWadeDepth || slope > 1.15_fx;
            if (h > 0.25_fx) {
                Fixed f = (fbm(Vec2{x, y} * 0.075_fx, seed + 20, 3) - 0.47_fx) * 6;
                for (int s = 1; s < 3; ++s) f -= falloff(center(t), center(start[s]), 15) * 3;
                forest[i] = static_cast<uint8_t>((clamp(f, 0, 1) * 255).floor());
            }
        }

    // Both camps must be able to reach each other on foot.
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
    return seen[static_cast<size_t>(idx(start[2]))] && reached > static_cast<size_t>(N * N / 2);
}

}  // namespace sim
