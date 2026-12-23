// Smooth randomness from which land is made. The same seed gives the same hills on every machine.
#pragma once
#include "sim/map.h"

namespace sim {

inline uint32_t hash(int x, int y, uint32_t seed) {
    uint32_t h = seed + static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline Fixed smooth(Fixed t) { return t * t * (Fixed(3) - t * 2); }

inline Fixed valueNoise(Vec2 p, uint32_t seed) {  // [0, 1)
    const int xi = p.x.floor(), yi = p.y.floor();
    const Fixed fx = smooth(p.x - xi), fy = smooth(p.y - yi);
    auto v = [&](int dx, int dy) { return Fixed::fromRaw(hash(xi + dx, yi + dy, seed) & 0xFFFF); };
    return lerp(lerp(v(0, 0), v(1, 0), fx), lerp(v(0, 1), v(1, 1), fx), fy);
}

inline Fixed fbm(Vec2 p, uint32_t seed, int octaves) {  // roughly [0, 1)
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
inline Fixed falloff(Vec2 p, Vec2 c, Fixed radius) {
    return smooth(clamp(Fixed(1) - distance(p, c) / radius, 0, 1));
}

}  // namespace sim
