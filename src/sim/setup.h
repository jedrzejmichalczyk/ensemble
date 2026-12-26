// What the lands have in common when they are first filled with life.
#pragma once
#include <cstdlib>
#include "sim/helpers.h"

namespace sim {

struct Setup {
    World& w;

    bool free(Tile t) const { return w.walkable(t) && w.map_.height(t) > 0.12_fx; }

    // Drops `count` things in a loose cluster around a point.
    void cluster(Type t, Vec2 at, int count) const {
        for (int r = 0, left = count; r < 9 && left; ++r)
            for (int y = -r; y <= r && left; ++y)
                for (int x = -r; x <= r && left; ++x) {
                    if (std::max(std::abs(x), std::abs(y)) != r) continue;
                    const Tile c{at.x.floor() + x, at.y.floor() + y};
                    if (!free(c) || (r > 0 && w.rng_.range(0, 2) == 0)) continue;
                    w.spawn(t, 0, center(c));
                    --left;
                }
    }
    // A small wood, round and with gaps in it.
    void grove(Vec2 at, int count) const {
        for (int r = 0; r < 9 && count > 0; ++r)
            for (int y = -r; y <= r && count > 0; ++y)
                for (int x = -r; x <= r && count > 0; ++x) {
                    const int far = x * x + y * y;
                    if (const Tile c{at.x.floor() + x, at.y.floor() + y}; (!r || far > r * r - r) && far <= r * r + r && free(c) && w.rng_.range(0, 9) < 11 - r * 2) w.spawn(Type::Tree, 0, center(c)), --count;
                }
    }
    void clear(Tile t) const { if (const uint16_t s = w.occupant_[static_cast<size_t>(Map::idx(t))]) w.remove(w.ents_[s]); }
    void herd(Type t, Vec2 at, int count, uint8_t owner = 0) const {
        for (int i = 0, tries = 0; i < count && tries < 200; ++tries) {
            const Vec2 p = at + Vec2{w.rng_.between(-3, 3), w.rng_.between(-3, 3)};
            if (!free(tileOf(p))) continue;
            w.get(w.spawn(t, owner, p))->home = at;
            ++i;
        }
    }
    // Cattails along the water, spread over all of it that lies near enough. Where there is no water they grow in a damp hollow.
    void banks(Vec2 at, int reach, int count) const {
        std::vector<Tile> wet;
        for (int y = -reach; y <= reach; ++y)
            for (int x = -reach; x <= reach; ++x) {
                const Tile t{at.x.floor() + x, at.y.floor() + y};
                if (Map::inside(t) && w.walkable(t) && w.map_.height(t) < 0.06_fx && w.map_.height(t) > -0.3_fx && distance(center(t), at) < reach) wet.push_back(t);
            }
        int laid = 0;
        for (int i = 0; i < count && !wet.empty(); ++i) {
            const auto k = static_cast<size_t>(w.rng_.range(0, static_cast<int>(wet.size()) - 1));
            const Vec2 p = center(wet[k]);
            w.spawn(Type::Reeds, 0, p);
            std::erase_if(wet, [&](Tile t) { return distance(center(t), p) < 1.3_fx; });
            ++laid;
        }
        if (laid < std::min(count, 4)) cluster(Type::Reeds, around(at, 11), 4 - laid);
    }
    // A cave with its mouth towards the eye, and whoever has made it theirs.
    bool den(Vec2 at, Type beast, int count) const {
        const Tile c = tileOf(at);
        for (int y = -1; y <= 2; ++y)  // its own floor and the ground before it; behind it stands the mountain
            for (int x = -1; x <= 2; ++x)
                if (!free({c.x + x, c.y + y}) || w.map_.water({c.x + x, c.y + y})) return false;
        for (const Entity& e : w.ents_) if (e.type == Type::Cave && distance(e.pos, center(c)) < 14) return false;
        w.spawn(Type::Cave, 0, center(c));
        for (int i = 0; i < count; ++i) {
            const Vec2 p = center(c) + Vec2{2.6_fx - Fixed(i), 2.2_fx + Fixed(i)};
            w.get(w.spawn(beast, 0, p))->home = p;
        }
        return true;
    }
    Vec2 around(Vec2 c, Fixed r) const {
        for (int tries = 0; tries < 60; ++tries) {
            const Vec2 p = c + normalize({w.rng_.between(-1, 1), w.rng_.between(-1, 1) + 0.01_fx}) * r;
            if (free(tileOf(p))) return p;
        }
        return c;
    }
};

}  // namespace sim
