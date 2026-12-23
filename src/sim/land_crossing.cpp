// A range of mountains between two lands. It runs up and down the picture, so that one crosses it from left to right
// and sees both of its sides. Two ways lead to the other side: a high pass, short and cold, and a gorge, low and winding.
#include <algorithm>
#include "sim/noise.h"

namespace sim {

bool Map::crossing(uint32_t seed, Rng& rng) {
    // Measured along the picture: `across` grows to the right, `down` towards the eye, both 0 in the middle, in units of 0.71 tiles.
    struct Place { Fixed across, down; };
    auto at = [](Place p) { return Vec2{Fixed(N / 2) + (p.across + p.down) / 2, Fixed(N / 2) + (p.down - p.across) / 2}; };
    auto measure = [](Vec2 p) { return Place{p.x - p.y, p.x + p.y - N}; };

    const int home = rng.range(-6, 6), there = rng.range(-8, 8);
    start[0] = {N / 2, N / 2};
    start[1] = tileOf(at({-84, home}));
    start[2] = tileOf(at({84, there}));
    const Fixed passAt = rng.range(-22, -10), gorgeAt = rng.range(42, 47);
    constexpr Fixed kFoot = 44, kPass = 9.6_fx;     // from the crest to the plain; the height of the pass

    auto crest = [&](Fixed down) { return (valueNoise({down * 0.035_fx, 3.5_fx}, seed + 40) - 0.5_fx) * 26; };
    auto passLine = [&](Fixed across) { return passAt + (valueNoise({across * 0.06_fx, 7.5_fx}, seed + 41) - 0.5_fx) * 28; };
    auto gorgeLine = [&](Fixed across) { return gorgeAt + (valueNoise({across * 0.08_fx, 9.5_fx}, seed + 42) - 0.5_fx) * 30; };
    auto plain = [&](Vec2 p) {
        Fixed h = 0.5_fx + fbm(p * 0.05_fx, seed, 4) * 2.6_fx;
        for (int s = 1; s < 3; ++s) h = lerp(h, 1.1_fx, falloff(p, center(start[s]), 17));
        return h;
    };
    // The foot of the range runs in and out: spurs and hollows.
    auto offCrest = [&](Vec2 p, Place q) {
        const Fixed ragged = 0.72_fx + 0.62_fx * valueNoise(p * 0.085_fx, seed + 47);
        const Fixed way = min(abs(q.down - passLine(q.across)), abs(q.down - gorgeLine(q.across)));     // but not beside the ways
        return abs(q.across - crest(q.down)) / (kFoot * lerp(1, ragged, clamp((way - 12) / 10, 0, 1)));
    };
    // How high the range stands here. It is lower wherever it would hide a way behind it.
    auto range = [&](Vec2 p) {
        const Place q = measure(p);
        const Fixed off = offCrest(p, q);
        if (off >= 1) return 0_fx;
        const Fixed rise = Fixed(1) - off;
        const Fixed behind = passLine(q.across) - q.down, before = gorgeLine(q.across) - q.down;
        const Fixed peak = valueNoise(p * 0.075_fx, seed + 48), sharp = Fixed(1) - abs(peak * 2 - 1);      // ridges between hollows
        const Fixed top = behind > 0 ? 11 + clamp(behind / 22, 0, 1) * (2 + sharp * 11) : before > 0 ? 10 + clamp(-behind / 26, 0, 1) * (sharp * 5) : 3.4_fx;
        // Meadows first, then walls.
        const Fixed meadow = rise * 11 * (0.85_fx + 0.3_fx * valueNoise(p * 0.12_fx, seed + 43));
        const Fixed wall = clamp((rise - 0.36_fx) * 5, 0, 1) * (top - 5) * (0.7_fx + 0.6_fx * valueNoise(p * 0.24_fx, seed + 44));
        return min(meadow, 5.2_fx) * min(top / 5, 1) + max(wall, 0);
    };
    auto land = [&](Vec2 p) {
        const Place q = measure(p);
        Fixed h = plain(p) + range(p);
        const Fixed off = offCrest(p, q);
        if (off < 1.1_fx) {
            const Fixed gap = abs(q.down - passLine(q.across));                         // the pass: a ramp up, a saddle, a ramp down
            const Fixed ramp = 1.2_fx + (kPass - 1.2_fx) * smooth(clamp((Fixed(1) - off) * 1.12_fx, 0, 1));
            h = lerp(h, ramp + (valueNoise(p * 0.3_fx, seed + 45) - 0.5_fx) * 0.7_fx, smooth(clamp((10.5_fx - gap) / 4, 0, 1)) * clamp((1.1_fx - off) * 8, 0, 1));
            // Towards the eye the ground falls away beside the pass: nothing may hide the people on it, and there is an edge to mind.
            if (q.down > passLine(q.across)) {
                const Fixed drop = min(2.6_fx, (ramp - 1.2_fx) * 0.45_fx) * clamp((gap - 8.5_fx) / 2.5_fx, 0, 1);
                const Fixed most = ramp + 0.35_fx - drop + max(gap - 14, 0) * 0.17_fx;
                h = lerp(h, min(h, most), clamp((1.1_fx - off) * 8, 0, 1));
            }
            const Fixed cut = abs(q.down - gorgeLine(q.across));                        // the gorge: a river has sawn it to the root
            const Fixed bed = 0.55_fx + valueNoise(p * 0.3_fx, seed + 46) * 0.4_fx;
            h = lerp(h, bed, smooth(clamp((9.2_fx - cut) / 2.7_fx, 0, 1)) * clamp((1.1_fx - off) * 8, 0, 1));
        }
        // In front of it all a lake that no one can wade: nobody walks around the end of the mountains.
        const Fixed shore = min(q.down - gorgeLine(q.across) - 13, (62 - abs(q.across)) * 0.8_fx) + (valueNoise(p * 0.15_fx, seed + 49) - 0.5_fx) * 6;
        if (shore > 0) h = lerp(h, -1.6_fx, smooth(clamp(shore / 7, 0, 1)));
        return h;
    };

    ways.resize(2);
    for (int across = -48; across <= 48; across += 8) {
        ways[0].push_back(tileOf(at({across, passLine(across)})));
        ways[1].push_back(tileOf(at({across, gorgeLine(across)})));
    }

    // Caves open at the foot of walls that face the eye: on both sides below the pass, in the gorge, and near the good land.
    constexpr Vec2 kFront{0.7071_fx, 0.7071_fx};
    struct Mouth { Vec2 at; Fixed floor; };
    std::vector<Mouth> mouths;
    auto dig = [&](Place from, Fixed nearest) {
        const Vec2 line = at(from);
        const Fixed floor = land(line);
        for (Fixed v = 0; v < 11; v += 0.25_fx) {
            if (land(line - kFront * (v + 1.5_fx)) < floor + 1.3_fx) continue;
            if (v < nearest) return false;                                              // it would stand in the way
            const Vec2 mouth = center(tileOf(line - kFront * v));
            mouths.push_back({mouth, max(land(mouth + kFront), 0.6_fx)});
            caves.push_back(tileOf(mouth));
            return true;
        }
        return false;
    };
    auto carve = [&](Fixed across, auto&& way) {
        for (const int aside : {0, 2, -2, 4, -4, 6, -6})
            if (dig({across + aside, way(across + aside)}, 3.6_fx)) return;
    };
    const int side = rng.range(0, 1) ? 1 : -1;
    for (const int across : {-31, 31}) carve(across, passLine);
    for (const int across : {-26 * side, 0, 25 * side}) carve(across, gorgeLine);

    struct Lake { Vec2 at; Fixed radius; };
    const int away = rng.range(16, 22), aside = rng.range(-10, 10), pond = rng.range(17, 22);
    const Lake lakes[] = {{at({84 + aside, there + away * 2 - 8}), 11}, {at({-86, home + pond + 10}), 7}};

    for (int y = 0; y <= N; ++y)
        for (int x = 0; x <= N; ++x) {
            const Vec2 p{x, y};
            Fixed h = land(p);
            for (const Mouth& m : mouths) {
                const Fixed off = distance(p, m.at + kFront * 0.9_fx);
                if (off < 3.7_fx) h = lerp(h, m.floor, smooth(clamp((3.7_fx - off) / 1.1_fx, 0, 1)));
            }
            const Vec2 warped = p + Vec2{valueNoise(p * 0.16_fx, seed + 7) - 0.5_fx, valueNoise(p * 0.16_fx, seed + 8) - 0.5_fx} * 7;
            for (const Lake& l : lakes) h -= falloff(warped, l.at, l.radius) * 4.6_fx;
            const Fixed edge = min(min(Fixed(x), Fixed(N - x)), min(Fixed(y), Fixed(N - y)));
            const Fixed rim = clamp((8.5_fx - edge + valueNoise(p * 0.2_fx, seed + 9) * 3) / 7, 0, 1);
            const Fixed back = clamp((Fixed(N) - (x + y)) / 60, 0, 1);
            if (h > -0.3_fx) h = max(h, lerp(h, 2.6_fx + back * 3.4_fx + fbm(p * 0.22_fx, seed + 10, 3) * (3 + back * 4), smooth(rim)));
            height_[static_cast<size_t>(y * (N + 1) + x)] = max(h, -1.6_fx);
        }

    close();
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const Tile t{x, y};
            const Fixed h = height(t);
            if (h <= 0.25_fx || h >= kTreeLine) continue;
            const Fixed right = Fixed(x - y) / N;                                       // the good land is greener
            Fixed f = (fbm(Vec2{x, y} * 0.075_fx, seed + 20, 3) - 0.5_fx + right * 0.05_fx) * 6 - max(h - 3, 0) * 0.4_fx;
            for (int s = 1; s < 3; ++s) f -= falloff(center(t), center(start[s]), 15) * 3;
            if (abs(Fixed(x + y - N) - gorgeLine(x - y)) < 11) f = min(f, 0.18_fx);      // room to walk in the gorge
            forest[static_cast<size_t>(idx(t))] = static_cast<uint8_t>((clamp(f, 0, 1) * 255).floor());
        }
    // Both ways must be there, each by itself: walk from the old land to the new one with the middle of the other way shut.
    auto open = [&](size_t which) {
        std::vector<bool> shut(static_cast<size_t>(N * N));
        auto bar = [&](Tile c, int r) {
            for (int y = -r; y <= r; ++y)
                for (int x = -r; x <= r; ++x)
                    if (const Tile t{c.x + x, c.y + y}; inside(t)) shut[static_cast<size_t>(idx(t))] = true;
        };
        for (size_t i = 4; i < 9; ++i) bar(ways[1 - which][i], 6);
        for (const Tile c : caves) bar(c, 2);
        std::vector<Tile> next{start[1]};
        while (!next.empty()) {
            const Tile t = next.back();
            next.pop_back();
            if (t == start[2]) return true;
            for (const Tile n : {Tile{t.x + 1, t.y}, Tile{t.x - 1, t.y}, Tile{t.x, t.y + 1}, Tile{t.x, t.y - 1}})
                if (inside(n) && passableGround(n) && !shut[static_cast<size_t>(idx(n))]) {
                    shut[static_cast<size_t>(idx(n))] = true;
                    next.push_back(n);
                }
        }
        return false;
    };
    return caves.size() >= 4 && passableGround(start[2]) && open(0) && open(1);
}

}  // namespace sim
