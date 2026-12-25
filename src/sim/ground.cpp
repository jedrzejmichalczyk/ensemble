// The ground under everybody's feet: how it changes, and what it costs to cross it.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

constexpr int kSteepEarth = 5;                                      // tenths within one step

// Once a second.
void World::changeGround() {
    const bool cold = winter();
    for (size_t i = 0; i < ground_.snow.size(); ++i) {
        uint16_t &s = ground_.snow[i], &w = ground_.worn[i];
        if (cold && high_[i] >= 0) {
            const int most = map_.forest[i] > 120 ? kDeepSnow * 55 / 100 : kDeepSnow;       // the boughs hold some of it back
            if (s < most) s = static_cast<uint16_t>(std::min(s + 3, most));
        } else if (high_[i] > (kSnowLine * 10).floor()) {                                   // never melts up there
            if (s < kDeepSnow * 70 / 100) ++s;
        } else if (s) s = static_cast<uint16_t>(std::max(s - 12, 0));
        w = static_cast<uint16_t>(w - w * 3 / 4000 - (w > 0));
        ground_.ash[i] = static_cast<uint16_t>(ground_.ash[i] - (ground_.ash[i] > 0));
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
    if (rough_[i] >= kSteepEarth) f = f * (e.type == Type::Mammoth ? 0.8_fx : 0.5_fx);        // loose earth gives way under the feet
    else if (person) f = f * (Fixed(1) + Fixed::ratio(std::min<int>(ground_.worn[i], kWellWorn), kWellWorn) * 0.1_fx);
    if (const Entity* o = occupantOf(t); o && isBarrier(o->type) && o->built()) {
        if (o->type == Type::Fence) f = f * (person ? 0.35_fx : 0.7_fx);
        else if (o->type == Type::Palisade) f = f * 0.15_fx;                                   // up a notched log and down again
    }
    return f;
}

// The same for the path-finder, in tenths of a tile on top of the distance.
uint32_t World::toll(size_t from, size_t to, Gait as) const {
    const int up = high_[to] - high_[from];
    int more = 0;
    if (rough_[to] >= kSteepEarth) more += as == Gait::Herd ? 30 : as == Gait::Great ? 15 : 8;
    if (occupant_[to]) {
        const Entity& o = ents_[occupant_[to]];
        if (o.type == Type::Fence && o.built()) more += as == Gait::Great ? 12 : 25;
        if (o.type == Type::Palisade && o.built()) more += 150;
        if (o.type == Type::TrapPit && as == peopleOf(o.owner)) more += 40;     // they know where it is
    }
    return static_cast<uint32_t>((up > 0 ? up * 8 / 10 : 0) + ground_.snow[to] / 140 + (ground_.worn[to] < kWellWorn / 3) + (high_[to] < 0 ? 8 : 0) + (ground_.fire[to] ? 90 : 0) + more);
}

// ... and for a straight walk from a to b, distance included.
uint32_t World::tollOf(Vec2 a, Vec2 b, Gait as) const {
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
        extra += static_cast<int>(toll(last, at, as));
        last = at;
    }
    return crossed ? sum + static_cast<uint32_t>(extra) : sum;
}

// --- fire and wind ---------------------------------------------------------------------------------

bool World::dry(size_t i) const {
    const Tile t{static_cast<int>(i) % Map::N, static_cast<int>(i) / Map::N};
    if (ground_.fire[i] || ground_.ash[i] || ground_.snow[i] > 60 || high_[i] < 1 || ground_.worn[i] > kWellWorn / 2 || !map_.passableGround(t)) return false;
    if (rough_[i] >= kSteepEarth) return false;                     // bare earth, for good
    if (const Entity* o = occupantOf(t); o && isBuilding(o->type) && !isBarrier(o->type) && !liesLow(o->type)) return false;    // see burnOn
    return chance(static_cast<uint32_t>(i) * 7 + static_cast<uint32_t>(seed_)) > 0.10_fx;   // here and there a damp hollow
}

void World::light(size_t i) {
    const Entity* o = occupant_[i] ? &ents_[occupant_[i]] : nullptr;
    ground_.fire[i] = o && o->type == Type::Tree ? 12 : 5;
    ground_.ash[i] = kAshes;
    burning_.push_back(static_cast<uint16_t>(i));
}

// Once a second: the fire eats on, with the wind and uphill.
void World::burnOn() {
    if (burning_.empty()) return;
    static constexpr int kDry[6] = {35, 65, 100, 90, 0, 0};        // by the season: grass is driest before the leaves fall
    const int season = kDry[day() % 6];
    const std::vector<uint16_t> alight = burning_;
    burning_.clear();
    for (const uint16_t i : alight) {
        const Tile t{i % Map::N, i / Map::N};
        for (int d = 0; d < 8; ++d) {
            const Vec2 way = kCompass[d];
            const Tile n{t.x + (way.x > 0.5_fx) - (way.x < -0.5_fx), t.y + (way.y > 0.5_fx) - (way.y < -0.5_fx)};
            if (!Map::inside(n)) continue;
            const auto ni = static_cast<size_t>(Map::idx(n));
            if (!dry(ni)) continue;
            const Fixed blown = clamp(Fixed(1) + dot(way, wind_) * 2, 0.12_fx, 3);
            const Fixed climb = clamp(Fixed(1) + Fixed::ratio(high_[ni] - high_[i], 10) * 0.8_fx, 0.5_fx, 2);
            const Fixed odds = Fixed(d < 4 ? 78 : 52) * (occupant_[ni] ? 0.42_fx : 1_fx) * blown * climb * Fixed::ratio(season, 100);
            if (rng_.range(0, 999) < odds.floor()) light(ni);
        }
        if (--ground_.fire[i]) { burning_.push_back(i); continue; }
        if (!occupant_[i]) continue;
        Entity& o = ents_[occupant_[i]];                            // burnt out
        if (o.type == Type::Tree && !o.burnt) { o.burnt = true; o.amount = std::max(1, o.amount * 2 / 3); }
        else if (o.type == Type::BerryBush) o.amount = std::min(o.amount, 3);
    }
    for (size_t k = 0; k < actors_.size(); ++k) {
        Entity& b = ents_[actors_[k]];
        if (!isBuilding(b.type) || b.type == Type::Cave || b.type == Type::EarthHouse || liesLow(b.type)) continue;
        const Fixed half = Fixed::ratio(def(b.type).footprint, 2) + 0.6_fx;
        int near = 0;
        for (const uint16_t i : burning_) {
            const Vec2 q = center({i % Map::N, i / Map::N}) - b.pos;
            near += abs(q.x) < half && abs(q.y) < half;
        }
        if (near) hurt(b, 3 * std::min(near, 4), Cause::Fire);
    }
    for (uint8_t p = 1; p < kPlayers; ++p) {
        const Entity* camp = nullptr;
        for (uint16_t slot : actors_) if (ents_[slot].owner == p && ents_[slot].type == Type::Hearth) { camp = &ents_[slot]; break; }
        if (!camp || now_ % 200) continue;
        for (const uint16_t i : burning_)
            if (const Vec2 at = center({i % Map::N, i / Map::N}); distance(at, camp->pos) < 14) { emit({.kind = Event::Wildfire, .player = p, .at = at}); break; }
    }
}

// Every tick while something burns: away from it, all who can.
void World::fleeFire() {
    if (burning_.empty()) return;
    for (size_t k = 0; k < actors_.size(); ++k) {
        Entity& e = ents_[actors_[k]];
        if (!isMobile(e.type)) continue;
        const Tile c = tileOf(e.pos);
        const bool person = isHuman(e.type);
        if (!person && (now_ + actors_[k]) % 5) continue;
        const int r = person ? 2 : 4;
        Vec2 away{};
        Fixed least = 100;
        for (int y = c.y - r; y <= c.y + r; ++y)
            for (int x = c.x - r; x <= c.x + r; ++x)
                if (Map::inside({x, y}) && ground_.fire[static_cast<size_t>(Map::idx({x, y}))]) {
                    const Vec2 d = e.pos - center({x, y});
                    const Fixed l = length(d);
                    least = min(least, l);
                    away += d * (Fixed(1) / (l * l + 0.2_fx));
                }
        if (least > r) continue;
        if (least < 0.75_fx && now_ % 10 == 0) {
            hurt(e, 3, Cause::Fire);
            if (!isMobile(e.type)) continue;                        // that was too much
        }
        if (e.downed() || (away.x.raw == 0 && away.y.raw == 0)) continue;
        const Vec2 dir = normalize(away);
        if (person) {
            if (least > 1.7_fx) continue;
            if (!e.sick) sidestep(e, dir);
        } else if (e.task != Task::Flee && !e.airborne) {                          // herds run before it, and the hunters know that
            idle(e);
            e.task = Task::Flee;
            if (overTheEdge(e, dir)) continue;
            const Vec2 stray{rng_.between(-2, 2), rng_.between(-2, 2)};    // one draw after the other, see Map
            const Fixed far = rng_.between(6, 10);
            walkTo(e, e.pos + dir * far + stray);
        }
    }
}

// Somebody carries an ember to the dry grass.
void World::kindle(Entity& e) {
    if (distance(e.pos, e.goal) > 1.6_fx && e.work == Work::None) {
        if (e.step >= e.path.size() || follow(e)) {
            if (distance(e.pos, e.goal) > 1.6_fx) { idle(e); e.lastWork = Type::None; }     // no way there
        }
        return;
    }
    halt(e);
    e.work = Work::Swing;
    turnTo(e, e.home);
    if (++e.workTick < 40) return;
    const auto i = static_cast<size_t>(Map::idx(tileOf(e.home)));
    if (dry(i)) {
        light(i);
        for (const Vec2 d : {Vec2{1, 0}, Vec2{-1, 0}, Vec2{0, 1}, Vec2{0, -1}})      // along a line of tinder, so that it takes
            if (const Tile t = tileOf(e.home + d); Map::inside(t) && distance(center(t), e.pos) > 1 && dry(static_cast<size_t>(Map::idx(t)))) light(static_cast<size_t>(Map::idx(t)));
        emit({.kind = Event::Kindled, .player = e.owner, .at = e.home, .who = e.id});
    } else emit({.kind = Event::Denied, .player = e.owner, .at = e.home, .value = static_cast<int>(Deny::Damp)});
    e.home = e.pos;
    idle(e);
    e.lastWork = Type::None;
}

// The wind wanders. On a dry evening the sky may do what people do with embers.
void World::weather() {
    if (now_ % 100 == 0) {
        wind_ = wind_ * 0.96_fx + Vec2{rng_.between(-0.12_fx, 0.12_fx), rng_.between(-0.12_fx, 0.12_fx)};
        if (const Fixed l = length(wind_); l > 1) wind_ = wind_ * (Fixed(1) / l);
    }
    const int season = day() % 6;
    if ((season != 2 && season != 3) || dayTick() != kDayTicks * 66 / 100 || rng_.range(0, 99) >= 40) return;
    for (int tries = 0; tries < 60; ++tries) {
        const Tile t{rng_.range(4, Map::N - 5), rng_.range(4, Map::N - 5)};
        const auto i = static_cast<size_t>(Map::idx(t));
        const bool camp = std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].owner && isBuilding(ents_[s].type) && distance(ents_[s].pos, center(t)) < 18; });
        if (camp || !dry(i)) continue;
        light(i);
        for (uint8_t p = 1; p < kPlayers; ++p) emit({.kind = Event::Lightning, .player = p, .at = center(t)});
        return;
    }
}

}  // namespace sim
