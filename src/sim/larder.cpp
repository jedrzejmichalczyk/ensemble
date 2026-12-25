// What there is to eat, how it keeps, and what the body needs. Meat comes raw: the fire cooks what the evening takes, racks
// and smokehouses make the rest last. Berries, roots and nuts each have their season. And nobody lives on lean meat alone.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

// Six days make a year: thaw, two of summer, autumn, two of winter.
Season World::season() const {
    constexpr Season of[] = {Season::Spring, Season::Summer, Season::Summer, Season::Autumn, Season::Winter, Season::Winter};
    return of[day() % 6];
}

bool World::ripe(Type t) const {
    const Season s = season();
    switch (t) {
        case Type::BerryBush: return s == Season::Summer || s == Season::Autumn;
        case Type::Hazel: return s == Season::Autumn;
        case Type::Reeds: return s != Season::Winter;           // the roots are frozen into the bank
        default: return true;
    }
}

// Whatever is eaten first is what would not have kept.
int Player::eat(int n) {
    const int asked = n;
    for (int* have : {&food, &berries, &dried, &roots, &nuts, &parts.fat}) {
        const int take = std::min(n, *have);
        *have -= take;
        n -= take;
    }
    return asked - n;
}

// The hungry come before the stores.
int Player::feed(int n) {
    const int paid = std::min(n, owed);
    owed -= paid;
    if (!owed) hungry = 0;
    return n - paid;
}

// Home with it: everything has its own place.
void World::shelve(Player& pl, Type from, int n) {
    switch (from) {
        case Type::Carcass: case Type::Shoal: case Type::Snare: pl.raw += n; break;
        case Type::BerryBush: pl.berries += pl.feed(n); break;
        case Type::Reeds: pl.roots += pl.feed(pl.has(Tech::Grindstone) ? n * 3 / 2 : n); break;
        case Type::Hazel: pl.nuts += pl.feed(n); break;
        case Type::Tree: pl.wood += n; break;
        case Type::Flint: pl.stone += n; break;
        default: pl.dried += pl.feed(n); break;                 // loot: thieves take what keeps
    }
}

// Racks want a dry day, the smokehouse wants wood. What they make will still be there in spring.
void World::cure(const Entity& b) {
    Player& pl = players_[b.owner];
    if (!b.built() || pl.raw <= 0) return;
    if (b.type == Type::DryingRack) {
        if (winter() || night() || (now_ + b.id.v) % kDryTicks) return;
    } else {
        if ((now_ + b.id.v) % kSmokeTicks) return;
        if (!pl.wood) return;
        if ((now_ + b.id.v) % (kSmokeTicks * 12) == 0) --pl.wood;
    }
    --pl.raw;
    ++pl.dried;
}

int World::roasting(int p) const {
    int n = 0;
    for (uint16_t s : actors_) if (ents_[s].type == Type::RoastPit && ents_[s].owner == p) n += ents_[s].amount;
    return n;
}

// A day of a roasting pit: a fire on its stones, meat between them and earth on top, a feast. No more goes in than the evening will take.
void World::roast(Entity& pit) {
    Player& pl = players_[pit.owner];
    if (!pit.built()) return;
    if (dayTick() == kStoke && pl.raw && pl.wood >= kRoastWood && !pl.marching) { pl.wood -= kRoastWood; pit.fuel = kRoastWood; }
    if (dayTick() == kBury && pit.fuel) {
        const int lacks = mealFor(pit.owner) + pl.owed - pl.food - roasted(roasting(pit.owner));
        pit.amount = std::clamp((lacks * 5 + 7) / 8, 0, std::min(pl.raw, kRoast));
        pl.raw -= pit.amount;
        pit.fuel = 0;
    }
    if (dayTick() == kUnearth && pit.amount) {
        const int meat = roasted(pit.amount);
        pit.amount = 0;
        pit.landedAt = now_;
        pl.food += pl.feed(meat);
        emit({.kind = Event::Unearthed, .player = pit.owner, .at = pit.pos, .who = pit.id, .value = meat});
    }
}

bool World::cellar(size_t p) const {
    return std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::Cave && ents_[s].owner == p; });
}

// Raw meat goes bad by the hour. The frost keeps it, and a cave slows it down.
void World::rot() {
    if (winter()) return;
    for (size_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        const int kept = cold(static_cast<int>(p)), bare = pl.raw - kept;           // what lies in the pits rots four times slower
        int lost = bare && !(cellar(p) && now_ % 200) ? std::min(bare, 1 + bare / 60) : 0;
        if (kept && now_ % 400 == 0) lost += 1 + kept / 60;
        pl.raw -= lost;
        pl.spoiled += lost;
    }
}

// Every morning: half of what was cooked and not eaten, and a quarter of the berries.
void World::spoil() {
    // Every hearth and rack has a winter store of fat and smoked meat that its people do not touch. Raiders do.
    for (uint16_t s : actors_)
        if (Entity& b = ents_[s]; (b.type == Type::Hearth || b.type == Type::DryingRack) && b.built()) b.amount = std::min(b.amount + def(b.type).amount / 5, def(b.type).amount);
    for (uint8_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        const int cool = cellar(p) ? 2 : 1, stale = pl.food / (2 * cool), soft = pl.berries / (4 * cool);
        pl.food -= stale;
        pl.berries -= soft;
        const int lost = pl.spoiled + stale + soft;
        pl.spoiled = 0;
        if (lost >= 10) emit({.kind = Event::Spoiled, .player = p, .value = lost});
    }
}

// A third of every meal has to be something else than lean meat: plants, or fat. If there is none, bones are cracked for
// their marrow. People who go without for long fall ill with full stomachs.
void World::eveningMeal() {
    for (int p = 1; p < kPlayers; ++p) {
        Player& pl = players_[static_cast<size_t>(p)];
        if (!pl.alive) continue;
        const int need = mealFor(p), rich = need / 3;
        int left = need, want = rich;
        for (int* have : {&pl.berries, &pl.roots, &pl.nuts, &pl.parts.fat}) {
            const int take = std::min(want, *have);
            *have -= take;
            want -= take;
            left -= take;
        }
        const int marrow = pl.has(Tech::Boiling) ? 2 * kMarrow : kMarrow, bones = std::min((want + marrow - 1) / marrow, pl.parts.bone);
        pl.parts.bone -= bones;
        const int sucked = std::min(want, bones * marrow);
        want -= sucked;
        left -= sucked;
        left -= pl.eat(left);
        const int raw = std::min(left, pl.raw);
        pl.raw -= raw;
        left -= raw;
        pl.owed = std::min(pl.owed + left, need);                   // one full meal makes up for everything
        pl.hungry = pl.owed ? pl.hungry + 1 : 0;
        pl.lean = want * 2 > rich ? pl.lean + 1 : 0;
        // Raw meat fills the belly, but not everybody keeps it down.
        for (uint16_t s : actors_)
            if (Entity& e = ents_[s]; e.owner == p && isHuman(e.type)) {
                if (raw > 0 && rng_.range(0, need * 2) < raw) sicken(e);
                else if (pl.lean > 1 && rng_.range(0, 5) == 0) sicken(e);
            }
        emit({.kind = pl.owed ? Event::Hungry : Event::Meal, .player = static_cast<uint8_t>(p), .value = pl.owed ? pl.hungry : need});
        if (bones) emit({.kind = Event::Marrow, .player = static_cast<uint8_t>(p), .value = bones});
        if (pl.lean) emit({.kind = Event::Lean, .player = static_cast<uint8_t>(p), .value = pl.lean});
    }
}

// The bushes fill once a year. Reeds creep back; whoever digs up the whole bank waits long.
void World::grow(Entity& e) {
    const uint32_t beat = now_ + (e.id.v & 0xFFFF);
    const bool dawn = dayTick() == kDayTicks * 21 / 100;
    if (e.type == Type::BerryBush && dawn && day() % 6 == 1) e.amount = std::max(e.amount, def(e.type).amount);
    if (e.type == Type::Hazel && dawn && season() == Season::Autumn) e.amount = def(e.type).amount;
    if (e.type == Type::Hazel && season() == Season::Winter) e.amount = 0;          // the squirrels had the rest
    if (e.type == Type::Reeds && beat % 700 == 0 && !winter()) e.amount = std::min(e.amount + 1, def(e.type).amount);
}

bool World::haresCome(Vec2 at) const {
    return std::none_of(ents_.begin(), ents_.end(), [&](const Entity& o) {
        return isBuilding(o.type) && o.type != Type::Cave && !isBarrier(o.type) && !liesLow(o.type) && o.pos != at && distance(o.pos, at) < (o.type == Type::Snare ? 4 : 6);
    });
}

// Hares come at night and at noon, but not where people stand about.
void World::lure(Entity& s) {
    if (!s.built() || s.amount >= kHare * 2 || (now_ + s.id.v * 7) % 400 || rng_.range(0, 99) >= (winter() ? 12 : 18)) return;
    bool quiet = haresCome(s.pos);
    nearby(s.pos, 3, [&](const Entity& e) { quiet &= !isHuman(e.type) || distance(e.pos, s.pos) > 2.5_fx; });
    if (!quiet) return;
    s.amount += kHare;
    ++s.parts.fur;
    emit({.kind = Event::Snared, .player = s.owner, .at = s.pos, .who = s.id});
}

// The round of the snares: from one to the next in the order they were set, home when the arms are full or the round is done.
// No beast comes near while somebody stands about, so between two rounds they sit at home.
void World::trap(Entity& e) {
    if (e.spell > now_) {
        e.work = Work::None;
        e.workTick = 0;
        const Entity* home = nearestDropoff(e, Res::Food);
        if (home && approach(e, *home, 1.5_fx)) turnTo(e, home->pos);
        return;
    }
    Entity* s = get(e.target);
    Entity *next = nullptr, *start = nullptr;
    const uint32_t at = s ? s->id.v & 0xFFFF : 0;
    for (uint16_t slot : actors_)
        if (Entity& o = ents_[slot]; isTrap(o.type) && o.owner == e.owner && o.built() && reachable(e.pos, o, peopleOf(e.owner))) {
            if (!start) start = &o;
            if (!next && slot > at) next = &o;
        }
    if (!start) {
        if (e.cargo) { e.task = Task::Return; halt(e); return; }
        emit({.kind = Event::NoWork, .player = e.owner, .at = e.pos, .target = e.id, .type = Type::Snare});
        idle(e);
        e.lastWork = Type::None;
        return;
    }
    if (!s || !isTrap(s->type) || s->owner != e.owner || !s->built() || e.stuck > 80) {
        e.stuck = 0;
        halt(e);
        e.target = (next ? next : start)->id;
        return;
    }
    if (!approach(e, *s, kBuildReach)) { e.work = Work::None; e.workTick = 0; return; }
    if (s->type == Type::TrapPit && s->amount && watchPit(e, *s)) return;
    if (s->type == Type::Snare || e.workTick) e.work = Work::Swing;
    turnTo(e, s->pos);
    if (++e.workTick < (s->type == Type::Snare && s->amount ? 40 : 16)) return;
    e.workTick = 0;
    e.work = Work::None;
    if (s->type == Type::Snare && s->amount) {
        if (e.cargo && e.cargoFrom != Type::Snare) e.cargo = 0;
        e.cargoRes = Res::Food;
        e.cargoFrom = Type::Snare;
        e.cargo += s->amount;
        e.parts.add(s->parts);
        s->amount = 0;
        s->parts = {};
        emit({.kind = Event::Strike, .player = e.owner, .at = s->pos, .who = e.id, .target = s->id, .type = Type::Snare});
    }
    halt(e);
    e.home = s->pos;
    const bool round = !next;
    if (round) e.spell = now_ + 20 * kTicksPerSecond;
    e.target = (next ? next : start)->id;
    if (e.cargo && (round || e.cargo >= kHare * 3)) e.task = Task::Return;
}

}  // namespace sim
