// One wide valley with a long lake and single mountains, closed all around. The further north, the fewer mountains, and the last land ends at the sea.
#include <algorithm>
#include "sim/noise.h"

namespace sim {

bool Map::valley(uint32_t seed, Rng& rng, Shape shape) {
    const bool before = shape == Shape::Before;
    start[0] = {N / 2, N / 2};
    start[1] = {rng.range(27, 33), rng.range(56, 70)};
    start[2] = {N - 1 - start[1].x, N - 1 - start[1].y};

    // One big lake somewhere central, and a fishing pond within reach of each camp.
    struct Lake { Vec2 at; Fixed radius; };
    const Vec2 mid = center(start[0]) + Vec2{Fixed(rng.range(-8, 8)), Fixed(rng.range(-16, 16))};
    const Vec2 pond{Fixed(rng.range(10, 13)), Fixed(-rng.range(9, 12))};
    const Lake lakes[] = {{mid, 24}, {center(start[1]) + pond, 11}, {center(start[2]) - pond, 11}};
    // That was before. Now it is one long lake that winds from a bay below the one camp to a bay below the other, and everybody lives by it. Its shore is
    // flat, so one can wade in almost anywhere, and at two places one can wade across.
    const Vec2 out = pond + Vec2{2, -2}, bays[] = {center(start[1]) + out, mid, center(start[2]) - out};
    struct Where { Fixed off, along; };                             // steps from the middle line, and how far along it: 0 to 2
    auto onLake = [&](Vec2 p) {
        Where best{1000, 0};
        for (int i = 0; i < 2; ++i) {
            const Vec2 way = bays[i + 1] - bays[i];
            const Fixed t = clamp(dot(p - bays[i], way) / dot(way, way), 0, 1);
            if (const Fixed off = distance(p, bays[i] + way * t); off < best.off) best = {off, t + i};
        }
        return best;
    };
    auto sunk = [&](Vec2 p, Fixed h) {
        const Where w = onLake(p);
        const Fixed wide = lerp(17, 30, smooth(clamp(Fixed(1) - abs(w.along - 1), 0, 1)));
        h -= smooth(clamp(Fixed(1) - w.off / wide, 0, 1)) * 4.6_fx;
        if (h < 0.4_fx) h = 0.4_fx - (0.4_fx - h) * 0.42_fx;        // a beach, and shallows before it gets deep
        for (const Fixed ford : {0.5_fx, 1.5_fx})
            if (const Fixed near = abs(w.along - ford) * 26; near < 3 && h < -0.22_fx) h = lerp(-0.22_fx, h, smooth(clamp((near - 1) / 2, 0, 1)));
        return h;
    };

    // Mountains are beds of rock tipped up from the earth: a cliff on the side the eye sees, and a long
    // slope falling away behind it. Seen from above at a slant, such a mountain hides nothing.
    constexpr Vec2 kFront{0.7071_fx, 0.7071_fx}, kAlong{0.7071_fx, -0.7071_fx};
    struct Massif { Vec2 at; Fixed half, tall; };
    std::vector<Massif> massifs;
    const bool open = north >= kOpen, coast = north == kFarthest;
    const size_t massifCount = open ? coast ? 3 : 5 : static_cast<size_t>(10 - north);
    const int aside = rng.range(-5, 5), beyond = rng.range(20, 22);  // one draw at a time: compilers disagree about the order within a sum
    const Vec2 behind = kFront * -beyond + kAlong * aside;
    const Fixed wide = rng.range(9, 12), tall = Fixed(rng.range(56, 72)) / 10;
    for (int s = 1; s < 3 && !open; ++s) massifs.push_back({center(start[s]) + behind, wide, tall});  // one looms over each camp
    for (int tries = 0; tries < 300 && massifs.size() < massifCount; ++tries) {
        const Massif m{{rng.range(18, N - 18), rng.range(18, N - 18)}, rng.range(7, 15), Fixed(rng.range(42, 88)) / 10};
        bool room = distance(m.at, mid) > (before ? 24 : 30) && (before || onLake(m.at).off > 23);
        for (int s = 1; s < 3; ++s) room &= distance(m.at, center(start[s])) > 29 && distance(m.at, lakes[s].at) > 17;
        for (const Massif& o : massifs) room &= distance(m.at, o.at) > 24;
        room &= !coast || m.at.x + m.at.y > kShore + 34;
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
    // Steps from the sea, in the last land. The shore runs across the top of the picture, with bays in it.
    auto inland = [&](Vec2 p) { return (p.x + p.y - kShore + (valueNoise(p * 0.07_fx, seed + 41) - 0.5_fx) * 16) * 0.7071_fx; };
    auto plain = [&](Vec2 p) {
        Fixed h = 0.35_fx + fbm(p * 0.045_fx, seed, 4) * (open ? 2.4_fx : 3.2_fx);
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
            if (!before) h = sunk(warped, h);
            else for (const Lake& l : lakes) h -= falloff(warped, l.at, l.radius) * 4.6_fx;
            // A ring of mountains closes the valley, so the edge of the world has a reason to exist.
            const Fixed edge = min(min(Fixed(x), Fixed(N - x)), min(Fixed(y), Fixed(N - y)));
            const Fixed rim = clamp((8.5_fx - edge + valueNoise(p * 0.2_fx, seed + 9) * 3) / 7, 0, 1);
            // high at the back of the picture, low in front where it would only stand in the way
            const Fixed back = clamp((Fixed(N) - (x + y)) / 60, 0, 1);
            h = lerp(h, 2.6_fx + back * 3.4_fx + fbm(p * 0.22_fx, seed + 10, 3) * (3 + back * 4), smooth(rim));
            if (coast)
                if (const Fixed off = inland(p); off < 9) h = off < 0 ? max(off * 0.14_fx, -1.6_fx) : lerp(min(off * 0.13_fx, h), h, smooth(clamp((off - 3) / 6, 0, 1)));
            height_[static_cast<size_t>(y * (N + 1) + x)] = max(h, -1.6_fx);
        }

    const size_t reached = close();
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const Tile t{x, y};
            const Fixed h = height(t);
            if (h <= 0.25_fx || h >= 5) continue;
            Fixed f = (fbm(Vec2{x, y} * 0.075_fx, seed + 20, 3) - (before ? 0.47_fx : 0.57_fx)) * 6;      // woods, with a lot of open land between them
            for (int s = 1; s < 3; ++s) f -= falloff(center(t), center(start[s]), before ? 15 : 24) * 3;
            forest[static_cast<size_t>(idx(t))] = static_cast<uint8_t>((clamp(f, 0, 1) * 255 * kNorth[north].trees / 100).floor());
        }
    // Seals have their places along the shore. Each keeps some steps from the next.
    const Vec2 up = Vec2{-1, -1} * 0.7071_fx;
    for (int tries = 0; coast && tries < 4000 && holes.size() < 7; ++tries) {
        const int x = rng.range(6, kShore - 4);
        const Tile t{x, kShore - x + rng.range(-9, 12)};
        if (!inside(t) || !passableGround(t) || water(t) || height(t) > 0.55_fx) continue;
        for (int k = 1; k <= 4; ++k)
            if (const Vec2 sea = center(t) + up * k; inside(tileOf(sea)) && height(sea) < -0.25_fx) {
                if (std::none_of(holes.begin(), holes.end(), [&](const Hole& o) { return distance(o.shore, center(t)) < 9; })) holes.push_back({center(t), sea});
                break;
            }
    }
    if (coast && holes.size() < 5) return false;
    // Both camps must be able to reach each other on foot, and each must have a cave within a morning's walk.
    for (int s = 1; s < 3 && !open; ++s)
        if (std::none_of(caves.begin(), caves.end(), [&](Tile c) { return distance(center(c), center(start[s])) < 30; })) return false;
    return passableGround(start[2]) && reached > static_cast<size_t>(N * N * 2 / 5);
}

}  // namespace sim
