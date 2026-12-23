// The ground under everybody's feet: how it changes, and what it costs to cross it.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

// Once a second.
void World::changeGround() {
    const bool cold = winter();
    for (size_t i = 0; i < ground_.snow.size(); ++i) {
        uint16_t &s = ground_.snow[i], &w = ground_.worn[i];
        if (cold && high_[i] >= 0) {
            const int most = map_.forest[i] > 120 ? kDeepSnow * 55 / 100 : kDeepSnow;       // the boughs hold some of it back
            if (s < most) s = static_cast<uint16_t>(std::min(s + 3, most));
        } else if (s) s = static_cast<uint16_t>(std::max(s - 12, 0));
        w = static_cast<uint16_t>(w - w * 3 / 4000 - (w > 0));
    }
    for (uint16_t slot : actors_) {     // no snow lies around a fire
        const Entity& e = ents_[slot];
        if ((e.type != Type::Hearth && e.type != Type::Campfire) || !e.lit()) continue;
        const Tile c = tileOf(e.pos);
        for (int y = -3; y <= 3; ++y)
            for (int x = -3; x <= 3; ++x)
                if (const Tile t{c.x + x, c.y + y}; Map::inside(t) && x * x + y * y <= 9)
                    if (uint16_t& s = ground_.snow[static_cast<size_t>(Map::idx(t))]; s) s = static_cast<uint16_t>(std::max(s - 30, 0));
    }
}

// Every tick, for whoever has moved: feet pack the snow down and wear the grass away.
void World::tread(const Entity& e) {
    const Tile t = tileOf(e.pos);
    if (e.pos == e.prev || !Map::inside(t)) return;
    const auto i = static_cast<size_t>(Map::idx(t));
    const int weight = isHuman(e.type) ? 8 : e.type == Type::Mammoth ? 40 : e.type == Type::Bear ? 14 : 4;
    uint16_t &s = ground_.snow[i], &w = ground_.worn[i];
    constexpr int packed = 60;          // some always stays, and it is hard to walk on
    if (s > packed) s = static_cast<uint16_t>(std::max(s - weight, packed));
    if (isHuman(e.type)) w = static_cast<uint16_t>(std::min(w + 282, 65280));
}

// How well one gets on here in this direction: 1 on level grass.
Fixed World::going(const Entity& e, Vec2 dir) const {
    const Tile t = tileOf(e.pos);
    if (!Map::inside(t)) return 1;
    const auto i = static_cast<size_t>(Map::idx(t));
    const bool person = isHuman(e.type), laden = e.cargo > 0;
    const Fixed rise = clamp((map_.height(e.pos + dir * 0.4_fx) - map_.height(e.pos - dir * 0.4_fx)) / 0.8_fx, -1, 1.5_fx);
    Fixed f = 1;
    if (rise > 0) f = f / (Fixed(1) + rise * (!person ? 0.4_fx : laden ? 1.1_fx : 0.8_fx));
    else if (rise < -0.6_fx) f = 0.9_fx;                            // so steep that one has to watch one's step
    if (const int snow = ground_.snow[i]) {
        Fixed drag = 0.4_fx;
        if (person) drag = player(e.owner).has(Tech::Boots) ? 0.2_fx : laden ? 0.45_fx : 0.4_fx;
        else if (e.type == Type::Wolf) drag = 0.15_fx;
        else if (e.type == Type::Mammoth) drag = 0;
        else drag = 0.3_fx;
        f = f * (Fixed(1) - drag * Fixed::ratio(snow, kDeepSnow));
    }
    if (person) f = f * (Fixed(1) + Fixed::ratio(std::min<int>(ground_.worn[i], kWellWorn), kWellWorn) * 0.1_fx);
    return f;
}

// The same for the path-finder, in tenths of a tile on top of the distance.
uint32_t World::toll(size_t from, size_t to) const {
    const int up = high_[to] - high_[from];
    return static_cast<uint32_t>((up > 0 ? up * 8 / 10 : 0) + ground_.snow[to] / 140 + (ground_.worn[to] < kWellWorn / 3) + (high_[to] < 0 ? 8 : 0));
}

// ... and for a straight walk from a to b, distance included.
uint32_t World::tollOf(Vec2 a, Vec2 b) const {
    const Vec2 d = b - a;
    const Fixed len = length(d);
    const int n = std::max(1, (len * 1.4_fx).floor());
    auto last = static_cast<size_t>(Map::idx(tileOf(a)));
    uint32_t sum = static_cast<uint32_t>((len * 10).floor());
    int crossed = 0, extra = 0;
    for (int i = 1; i <= n; ++i) {
        const auto at = static_cast<size_t>(Map::idx(tileOf(a + d * Fixed::ratio(i, n))));
        if (at == last) continue;
        ++crossed;
        extra += static_cast<int>(toll(last, at));
        last = at;
    }
    return crossed ? sum + static_cast<uint32_t>(extra) : sum;
}

}  // namespace sim
