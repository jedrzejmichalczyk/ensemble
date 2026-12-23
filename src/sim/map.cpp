#include "sim/map.h"
#include <algorithm>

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
    caves.clear();

    start[0] = {N / 2, N / 2};
    start[1] = {rng.range(27, 33), rng.range(56, 70)};
    start[2] = {N - 1 - start[1].x, N - 1 - start[1].y};

    // One big lake somewhere central, and a fishing pond within reach of each camp.
    struct Lake { Vec2 at; Fixed radius; };
    const Vec2 mid = center(start[0]) + Vec2{Fixed(rng.range(-8, 8)), Fixed(rng.range(-16, 16))};
    const Vec2 pond{Fixed(rng.range(10, 13)), Fixed(-rng.range(9, 12))};
    const Lake lakes[] = {{mid, 24}, {center(start[1]) + pond, 11}, {center(start[2]) - pond, 11}};

    // Mountains are beds of rock tipped up from the earth: a cliff on the side the eye sees, and a long
    // slope falling away behind it. Seen from above at a slant, such a mountain hides nothing.
    constexpr Vec2 kFront{0.7071_fx, 0.7071_fx}, kAlong{0.7071_fx, -0.7071_fx};
    struct Massif { Vec2 at; Fixed half, tall; };
    std::vector<Massif> massifs;
    const int aside = rng.range(-5, 5), beyond = rng.range(20, 22);  // one draw at a time: compilers disagree about the order within a sum
    const Vec2 behind = kFront * -beyond + kAlong * aside;
    const Fixed wide = rng.range(9, 12), tall = Fixed(rng.range(56, 72)) / 10;
    for (int s = 1; s < 3; ++s) massifs.push_back({center(start[s]) + behind, wide, tall});  // one looms over each camp
    for (int tries = 0; tries < 300 && massifs.size() < 10; ++tries) {
        const Massif m{{rng.range(18, N - 18), rng.range(18, N - 18)}, rng.range(7, 15), Fixed(rng.range(42, 88)) / 10};
        bool room = distance(m.at, mid) > 24;
        for (int s = 1; s < 3; ++s) room &= distance(m.at, center(start[s])) > 29 && distance(m.at, lakes[s].at) > 17;
        for (const Massif& o : massifs) room &= distance(m.at, o.at) > 24;
        if (room) massifs.push_back(m);
    }
    auto lift = [&](Vec2 p) {  // how much rock there is above the plain
        const Vec2 q = p + Vec2{valueNoise(p * 0.21_fx, seed + 31) - 0.5_fx, valueNoise(p * 0.21_fx, seed + 32) - 0.5_fx} * 5;
        Fixed most = 0;
        for (const Massif& m : massifs) {
            const Vec2 d = q - m.at;
            const Fixed u = abs(dot(d, kAlong)) / m.half, v = dot(d, kFront);
            if (u >= 1 || v > 5) continue;
            const Fixed crest = (Fixed(1) - u * u * u) * (0.66_fx + 0.5_fx * valueNoise(p * 0.3_fx, seed + 33)) * m.tall;
            // the cliff falls in two steps with a ledge between; the back sinks half a unit to the tile
            const Fixed face = v < 0 ? Fixed(1) : v < 0.75_fx ? Fixed(1) - v * 0.8_fx : v < 2.2_fx ? 0.4_fx : max(0.4_fx - (v - 2.2_fx) * 0.6_fx, 0);
            most = max(most, v < 0 ? max(crest + v * 0.52_fx, 0) : crest * face);
        }
        return most;
    };
    auto plain = [&](Vec2 p) {
        Fixed h = 0.35_fx + fbm(p * 0.045_fx, seed, 4) * 3.2_fx;
        for (int s = 1; s < 3; ++s) h = lerp(h, 1.1_fx, falloff(p, center(start[s]), 17));
        return h;
    };
    // Caves open where a cliff meets the plain.
    struct Mouth { Vec2 at; Fixed floor; };
    std::vector<Mouth> mouths;
    for (const Massif& m : massifs)
        for (int k = -1; k <= 1; ++k) {
            if (k && m.half < 11) continue;
            const Vec2 line = m.at + kAlong * (m.half * k * 0.55_fx);
            Fixed v = -2;
            while (v < 9 && lift(line + kFront * v) > 0.3_fx) v += 0.25_fx;
            const Vec2 at = center(tileOf(line + kFront * (v + 0.4_fx)));
            if (v >= 9 || lift(line + kFront * (v - 2.8_fx)) < 1.6_fx) continue;  // no cliff here to speak of
            mouths.push_back({at, max(plain(at), 0.6_fx)});
            caves.push_back(tileOf(at));
        }

    for (int y = 0; y <= N; ++y)
        for (int x = 0; x <= N; ++x) {
            const Vec2 p{x, y};
            Fixed h = plain(p) + lift(p);
            for (const Mouth& m : mouths) {
                const Fixed off = distance(p, m.at + kFront * 0.9_fx);
                if (off < 3.7_fx) h = lerp(h, m.floor, smooth(clamp((3.7_fx - off) / 1.1_fx, 0, 1)));
            }
            const Vec2 warped = p + Vec2{valueNoise(p * 0.16_fx, seed + 7) - 0.5_fx, valueNoise(p * 0.16_fx, seed + 8) - 0.5_fx} * 7;
            for (const Lake& l : lakes) h -= falloff(warped, l.at, l.radius) * 4.6_fx;
            // A ring of mountains closes the valley, so the edge of the world has a reason to exist.
            const Fixed edge = min(min(Fixed(x), Fixed(N - x)), min(Fixed(y), Fixed(N - y)));
            const Fixed rim = clamp((8.5_fx - edge + valueNoise(p * 0.2_fx, seed + 9) * 3) / 7, 0, 1);
            // high at the back of the picture, low in front where it would only stand in the way
            const Fixed back = clamp((Fixed(N) - (x + y)) / 60, 0, 1);
            h = lerp(h, 2.6_fx + back * 3.4_fx + fbm(p * 0.22_fx, seed + 10, 3) * (3 + back * 4), smooth(rim));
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
            if (h > 0.25_fx && h < 5) {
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
    // Ledges nobody can climb to are part of the mountain.
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (const auto i = static_cast<size_t>(idx({x, y})); !seen[i] && height(Tile{x, y}) > 0_fx) solid_[i] = 1;
    // A cave whose floor is broken ground is no cave, and each camp must have one within a morning's walk.
    std::erase_if(caves, [&](Tile c) {
        for (int y = -1; y <= 2; ++y)
            for (int x = -1; x <= 2; ++x)
                if (const Tile t{c.x + x, c.y + y}; !passableGround(t) || height(t) < 0.15_fx) return true;
        return false;
    });
    for (int s = 1; s < 3; ++s)
        if (std::none_of(caves.begin(), caves.end(), [&](Tile c) { return distance(center(c), center(start[s])) < 30; })) return false;
    return seen[static_cast<size_t>(idx(start[2]))] && reached > static_cast<size_t>(N * N * 2 / 5);
}

uint64_t Map::fingerprint() const {
    uint64_t h = 1469598103934665603ULL;
    for (Fixed v : height_) h = (h ^ static_cast<uint64_t>(v.raw)) * 1099511628211ULL;
    for (uint8_t v : solid_) h = (h ^ v) * 1099511628211ULL;
    return h;
}

}  // namespace sim
