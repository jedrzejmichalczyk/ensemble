// Weather, meals, visitors: what happens by the hour and by the day.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

bool World::winter() const { return season() == Season::Winter; }

int World::temperature() const {
    // Six days make a year: mild, mild, crisp, deep cold, deep cold, thaw.
    static constexpr int byDay[] = {-3, 2, 1, -2, -10, -13};
    static constexpr int byHour[] = {-4, -5, -5, 0, 8, 13, 16, 17, 14, 9, 3, -1};  // from midnight
    const int slot = kDayTicks / 12, t = dayTick();
    const int a = byHour[t / slot % 12], b = byHour[(t / slot + 1) % 12];
    int hour = a + (b - a) * (t % slot) / slot;
    const Country& c = country();
    if (sun().dawn == sun().dusk) hour = hour / 4 - 3;              // no sun, no noon
    else if (!sun().dawn) hour = hour / 2 + 4;                      // no night either
    return hour + byDay[day() % 6] - (season() == Season::Summer ? c.colder / 2 : c.colder);
}

int World::temperature(Vec2 at) const { return temperature() - (max(map_.height(at) - 4, 0) * 2.8_fx).floor(); }

// The morning is clear. Towards noon clouds gather over the mountains and until late evening it storms up there; in winter
// it hardly ever stops. Whoever has watched it for a day knows when to be across.
Fixed World::storm() const {
    if (map_.kind != Land::Crossing) return 0;
    const int whim = static_cast<int>((seed_ / 7 + static_cast<uint64_t>(day()) * 37) % 9) - 4;                    // percent of a day, earlier or later
    const Fixed hour = Fixed::ratio(dayTick() * 100, kDayTicks), from = 47 + whim - (winter() ? 7 : 0), to = winter() ? 118 : 88;
    const Fixed late = hour < 20 ? hour + 100 : hour;                // the small hours belong to the evening before
    return clamp(min((late - from) / 5, (to - late) / 6), 0, 1) * (winter() ? 1_fx : 0.85_fx);
}
Fixed World::storm(Vec2 at) const { return storm() * clamp((map_.height(at) - 5) / 2, 0, 1); }

bool World::denned(const Entity& cave) const {
    return std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
        const Entity& e = ents_[s];
        return (e.type == Type::Wolf || e.type == Type::Lion || e.type == Type::Bear) && distance(e.pos, cave.pos) < 8;
    });
}

// Two or more of the other tribe lingering near the hearth do not go unnoticed: there is smoke, there are tracks.
void World::watchForStrangers() {
    for (uint8_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        if (pl.warned && now_ - pl.warned < 180 * kTicksPerSecond) continue;
        for (uint16_t h : actors_) {
            if (ents_[h].type != Type::Hearth || ents_[h].owner != p) continue;
            int count = 0;
            Vec2 at;
            for (uint16_t s : actors_)
                if (const Entity& e = ents_[s]; e.type == Type::Hunter && e.owner != p && e.task == Task::Idle && distance(e.pos, ents_[h].pos) < 27)
                    if (!count || distance(e.pos, at) < 6) { ++count; at = e.pos; }      // sitting together, waiting
            if (count < 2) continue;
            pl.warned = now_;
            pl.warnedAt = at;
            emit({.kind = Event::Strangers, .player = p, .at = at, .value = count});
            break;
        }
    }
}

void World::newcomers() {
    const std::vector<uint16_t> before = actors_;
    // Caves never stay empty for long: before winter a bear moves into any that people have left alone.
    if (day() % 6 == 3)
        for (uint16_t s : before) {
            if (ents_[s].type != Type::Cave || ents_[s].owner || denned(ents_[s]) || rng_.range(0, 1)) continue;
            const Vec2 at = ents_[s].pos + Vec2{2.5_fx, 2.5_fx};
            const bool people = std::any_of(before.begin(), before.end(), [&](uint16_t h) { return isHuman(ents_[h].type) && distance(ents_[h].pos, at) < 10; });
            if (!people && walkable(tileOf(at))) { const Id bear = spawn(Type::Bear, 0, at); get(bear)->home = at; }
        }
    // Bands that small did not last alone. Word of a warm fire travels, and now and then somebody comes to stay; and more often where there are no neighbours left.
    for (uint8_t p = 1; p < kPlayers; ++p) {
        const Player& pl = players_[p];
        // Beyond the last trees nobody keeps a second fire; but hunters roam there as well, and where the young have no partner one of them stays.
        const bool open = north() >= kOpen;
        const std::vector<Id> lonely = open ? unmarried(p) : std::vector<Id>{};
        if (!pl.alive || (map_.kind == Land::Crossing && !pl.arrived) || winter() || day() < 3 || (open ? lonely.empty() : pl.pop > (players_[3 - p].alive ? 6 : 14)) || pl.pop >= pl.popCap || pl.owed || rng_.range(0, 99) >= 40) continue;
        const Entity* fire = nullptr;
        for (uint16_t s : before) if (ents_[s].type == Type::Hearth && ents_[s].owner == p && ents_[s].lit()) fire = &ents_[s];
        if (!fire) continue;
        const Vec2 home = fire->pos;
        for (int tries = 0; tries < 60; ++tries) {
            const Vec2 at = home + normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx}) * 13;
            if (!Map::inside(tileOf(at)) || !walkable(tileOf(at)) || map_.water(tileOf(at)) || !reachable(at, *fire, peopleOf(p))) continue;
            int women = 0, men = 0;
            for (uint16_t s : before) if (const Entity& o = ents_[s]; o.owner == p && isHuman(o.type) && !o.old && (!open || std::find(lonely.begin(), lonely.end(), o.id) != lonely.end())) ++(her(o.name) ? women : men);
            const Id who = person(Type::Gatherer, p, at, women < men ? Sex::Her : women > men ? Sex::Him : Sex::Any);
            Entity& e = *get(who);
            players_[p].lives.back().came = true;
            e.task = Task::Move;
            e.home = home + Vec2{0, 3};
            walkTo(e, e.home);
            emit({.kind = Event::Joined, .player = p, .at = at, .who = who, .target = who});
            break;
        }
    }
}

void World::mourn() {
    for (size_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        // Whoever has a cave wall or a pole to paint the dead on mourns half as long. Music helps too.
        const bool wall = std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return (ents_[s].type == Type::Cave || ents_[s].type == Type::SpiritPole) && ents_[s].built() && ents_[s].owner && &players_[ents_[s].owner] == &pl; });
        if (pl.grief > 0 && !pl.unburied) pl.grief = std::max(0, pl.grief - (wall ? 2 : 1) * (pl.has(Tech::Flute) ? 2 : 1));
    }
}

// In autumn the deer come down from the heights in great herds, fat from the summer. They pass by, and in winter they are gone.
void World::passingHerds() {
    if (dayTick() != kDayTicks * 25 / 100) return;
    if (season() == Season::Winter) {
        const std::vector<uint16_t> before = actors_;
        for (uint16_t s : before)
            if (Entity& e = ents_[s]; e.type == Type::Deer && e.was == Type::Deer && !visible(1, tileOf(e.pos)) && !visible(2, tileOf(e.pos))) remove(e);
        return;
    }
    if (season() != Season::Autumn) return;
    for (uint8_t p = 1; p < kPlayers; ++p) {
        if (!players_[p].alive || (map_.kind == Land::Crossing && !players_[p].arrived)) continue;
        const Vec2 home = homeOf(p);
        for (int tries = 0; tries < 80; ++tries) {
            const Fixed far = rng_.between(17, 23);
            const Vec2 at = home + normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx}) * far;
            const Tile t = tileOf(at);
            if (!Map::inside(t) || !walkable(t) || map_.water(t) || !vast(t, Gait::Herd)) continue;
            for (int i = 0; i < 8; ++i) {
                Entity& e = *get(spawn(Type::Deer, 0, at + Vec2{Fixed::ratio(i % 4, 3), Fixed::ratio(i / 4, 3)}));
                e.home = at;
                e.was = Type::Deer;
            }
            emit({.kind = Event::Herds, .player = p, .at = at});
            break;
        }
    }
}

void World::wildlife() {
    passingHerds();
    if (day() % 6 == 0 && (dayTick() == kDayTicks * 35 / 100 || dayTick() == kDayTicks * 45 / 100 || dayTick() == kDayTicks * 60 / 100)) rockfall();  // the thaw
    if (dayTick() == kDayTicks * 40 / 100 && !winter()) {  // where the deer are gone, new ones wander in after a while
        for (uint8_t p = 1; p < kPlayers; ++p) {
            if (map_.kind == Land::Crossing && p == 1) continue;    // the old land is hunted out for good
            const Vec2 home = homeOf(p);
            if (std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::Deer && distance(ents_[s].pos, home) < 26; })) continue;
            for (int tries = 0; tries < 80; ++tries) {
                const Fixed far = rng_.between(18, 24);                 // one draw after the other, see Map
                const Vec2 at = home + normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx}) * far;
                const Tile t = tileOf(at);
                if (!Map::inside(t) || !walkable(t) || map_.water(t) || !vast(t, Gait::Herd)) continue;
                for (int i = 0; i < 4; ++i) get(spawn(Type::Deer, 0, at + Vec2{Fixed::ratio(i, 3), 0}))->home = at;
                break;
            }
        }
    }
    if (dayTick() == kDayTicks * 25 / 100 && !winter()) {  // a herd that is not hunted out grows back
        const std::vector<uint16_t> before = actors_;
        for (uint16_t s : before) {
            if (ents_[s].type != Type::Deer) continue;
            int herd = 0;
            for (uint16_t o : before) herd += ents_[o].type == Type::Deer && distance(ents_[o].pos, ents_[s].pos) < 9;
            if (herd < 2 || herd > 7 || rng_.range(0, 99) >= 40) continue;
            const Vec2 at = ents_[s].pos, home = ents_[s].home;
            get(spawn(Type::Deer, 0, at + Vec2{0.3_fx, 0}))->home = home;
        }
    }
}

// The elders remember where the great beasts live, and the others.
void World::rumours() {
    for (const auto& [day, beast] : {std::pair{1, Type::Mammoth}, std::pair{2, Type::Bear}, std::pair{3, Type::Hearth}}) {
        if (now_ - came_ != static_cast<uint32_t>(kDayTicks * day)) continue;
        for (uint8_t p = 1; p < kPlayers; ++p) {
            const Vec2 home = homeOf(p);
            const Entity* best = nullptr;
            for (const Entity& e : ents_)
                if (e.type == beast && e.owner != p && (!best || distance(e.pos, home) < distance(best->pos, home))) best = &e;
            if (best) emit({.kind = Event::Rumour, .player = p, .at = best->pos, .target = best->id, .type = beast});
        }
    }
}

}  // namespace sim
