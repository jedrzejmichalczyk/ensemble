// Digging, pits, fences and palisades: what people do to the land, and what the land then does to others.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include "sim/setup.h"
#include "sim/world.h"

using namespace sim;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static Entity& change(const Entity& e) { return const_cast<Entity&>(e); }
static Entity* first(const World& w, Type t, int owner, std::function<bool(const Entity&)> pred = {}) {
    for (const Entity& e : w.entities()) if (e.type == t && e.owner == owner && (!pred || pred(e))) return &change(e);
    return nullptr;
}
static int count(const World& w, Type t, bool built = false) {
    return static_cast<int>(std::count_if(w.entities().begin(), w.entities().end(), [&](const Entity& e) { return e.type == t && (!built || e.built()); }));
}
static Player& rich(World& w, int p) {
    Player& pl = const_cast<Player&>(w.player(p));
    pl.wood = pl.stone = pl.food = pl.dried = 3000;
    pl.parts = {200, 200, 200, 200};
    pl.tech.fill(true);
    return pl;
}
static std::vector<Id> crew(const World& w, int p) {
    std::vector<Id> out;
    for (const Entity& e : w.entities()) if (e.owner == p && e.type == Type::Gatherer && !w.child(e)) out.push_back(e.id);
    return out;
}
// Beasts would only disturb.
static void calm(World& w) { for (const Entity& e : w.entities()) if (isAnimal(e.type)) change(e).pos = change(e).home = {8, 8}, change(e).hp = 0, change(e).type = Type::Carcass; }
// A square of open grass near the camp, as wide as asked for.
static Vec2 meadow(const World& w, int p, int wide, int far = 8) {
    const Vec2 home = first(w, Type::Hearth, p)->pos;
    for (int r = far; r < 34; ++r)
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x) {
                if (std::max(std::abs(x), std::abs(y)) != r) continue;
                const Tile c{home.x.floor() + x, home.y.floor() + y};
                bool open = w.reachable(home + Vec2{0, 3}, center(c));
                for (int j = 0; j < wide && open; ++j)
                    for (int i = 0; i < wide && open; ++i) {
                        const Tile t{c.x + i, c.y + j};
                        open = w.walkable(t) && w.map().height(t) > 0.3_fx;
                        if (open) const_cast<std::vector<uint8_t>&>(w.sight(p))[static_cast<size_t>(Map::idx(t))] |= 2;
                    }
                if (open) return {Fixed(c.x), Fixed(c.y)};
            }
    CHECK(!"no meadow");
    return home;
}
static void work(World& w, int ticks, const std::function<bool()>& done = {}) {
    for (int i = 0; i < ticks && !(done && done()); ++i) w.tick();
}
static Fixed span(const World& w, Tile c, int n) {
    Fixed lo = 1000, hi = -1000;
    for (int y = 0; y <= n; ++y) for (int x = 0; x <= n; ++x) { lo = min(lo, w.map().vertex(c.x + x, c.y + y)); hi = max(hi, w.map().vertex(c.x + x, c.y + y)); }
    return hi - lo;
}

// A hut on a slope gets level ground first, and the more there is to move, the longer it takes.
static void roofsStandLevel() {
    int steep = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        World w(seed);
        calm(w);
        rich(w, 1);
        Tile where{};
        Fixed most = 0;
        const Vec2 home = first(w, Type::Hearth, 1)->pos;
        for (int y = -20; y <= 20; ++y)
            for (int x = -20; x <= 20; ++x) {
                const Tile c{home.x.floor() + x, home.y.floor() + y};
                if (!w.canPlace(1, Type::Hut, c) || !w.reachable(home + Vec2{0, 3}, center(c))) continue;
                bool soft = true;                                   // no rock and no other roof beside it
                for (int i = 0, n = def(Type::Hut).footprint; i < n * n; ++i) soft &= w.canPlace(1, Type::Ditch, {c.x + i % n, c.y + i / n});
                if (!soft) continue;
                if (const Fixed s = span(w, c, def(Type::Hut).footprint); s > most) { most = s; where = c; }
            }
        const Fixed half = Fixed::ratio(def(Type::Hut).footprint, 2);
        w.apply({.kind = Command::Build, .player = 1, .units = crew(w, 1), .at = Vec2{Fixed(where.x), Fixed(where.y)} + Vec2{half, half}, .type = Type::Hut});
        const Entity* hut = first(w, Type::Hut, 1, [](const Entity& e) { return !e.built(); });
        CHECK(hut && hut->progress < 0);
        if (!hut) continue;
        const Id id = hut->id;
        work(w, 4000, [&] { return w.find(id)->built(); });
        CHECK(w.find(id)->built());
        CHECK(w.find(id)->hp == def(Type::Hut).hp);
        CHECK(span(w, where, def(Type::Hut).footprint) < 0.05_fx);
        steep += most > 0.6_fx;
    }
    CHECK(steep >= 2);
}

// Ditch: a trough with a bank towards the camp. It is still there after saving, slows people, and stops a grass fire.
static void ditchesStay() {
    World w(5);
    calm(w);
    rich(w, 1);
    const uint64_t land = w.map().fingerprint();
    const Vec2 at = meadow(w, 1, 9, 12), home = first(w, Type::Hearth, 1)->pos;       // not at the hearth's own corner
    const Vec2 a = at + Vec2{1.5_fx, 4.5_fx}, b = at + Vec2{7.5_fx, 4.5_fx};
    CHECK(w.plan(1, Type::Ditch, a, b).size() == 7);
    w.apply({.kind = Command::Build, .player = 1, .units = crew(w, 1), .at = a, .type = Type::Ditch, .to = b});
    CHECK(count(w, Type::Ditch) == 7);
    work(w, 6000, [&] { return !count(w, Type::Ditch); });
    CHECK(!count(w, Type::Ditch));
    const int in = home.y > at.y + 4 ? 1 : -1;
    int deep = 0, bank = 0;
    for (int x = 2; x <= 7; ++x) {
        const int vx = at.x.floor() + x, vy = at.y.floor() + 4;
        deep += w.map().vertex(vx, vy) < w.map().wild(vx, vy) - 0.7_fx && w.map().vertex(vx, vy + 1) < w.map().wild(vx, vy + 1) - 0.7_fx;
        bank += w.map().vertex(vx, in > 0 ? vy + 2 : vy - 1) > w.map().wild(vx, in > 0 ? vy + 2 : vy - 1) + 0.4_fx;
    }
    std::printf("  %d deep, %d of the bank\n", deep, bank);
    CHECK(deep == 6 && bank == 6);
    CHECK(w.map().fingerprint() == land);
    CHECK(w.plan(1, Type::Ditch, a, b).empty());                    // it is there already
    const Tile slope{at.x.floor() + 4, at.y.floor() + 3};
    CHECK(!w.dry(static_cast<size_t>(Map::idx(slope))));

    auto copy = World::load(w.save());
    CHECK(copy && copy->checksum() == w.checksum());
    if (!copy) return;
    for (int y = 0; y <= Map::N; ++y) for (int x = 0; x <= Map::N; ++x) if (copy->map().vertex(x, y) != w.map().vertex(x, y)) { CHECK(!"the land differs"); return; }
    for (int i = 0; i < 1500; ++i) { w.tick(); copy->tick(); }
    CHECK(copy->checksum() == w.checksum());

    // And filled in again.
    w.apply({.kind = Command::Build, .player = 1, .units = crew(w, 1), .at = at + Vec2{1.5_fx, 1.5_fx}, .type = Type::Level, .to = at + Vec2{8.5_fx, 8.5_fx}});
    CHECK(count(w, Type::Level) > 40);
    work(w, 12000, [&] { return !count(w, Type::Level); });
    CHECK(!count(w, Type::Level));
    std::printf("  uneven by %d hundredths after levelling\n", (span(w, {at.x.floor() + 1, at.y.floor() + 1}, 8) * 100).floor());
    CHECK(span(w, {at.x.floor() + 1, at.y.floor() + 1}, 8) < 0.12_fx);
}

// Frozen ground takes four times as long, unless a fire burns beside it.
static void frostIsHard() {
    int took[3] = {};
    for (int k = 0; k < 3; ++k) {
        World w(3);
        calm(w);
        rich(w, 1).tech.fill(false);
        work(w, 100);
        const Vec2 at = meadow(w, 1, 5) + Vec2{2.5_fx, 2.5_fx};
        for (uint16_t& s : const_cast<Ground&>(w.ground()).snow) if (k) s = 600;
        if (k == 2) for (int y = -3; y <= 3; ++y) for (int x = -3; x <= 3; ++x) const_cast<Ground&>(w.ground()).snow[static_cast<size_t>(Map::idx({at.x.floor() + x, at.y.floor() + y}))] = 0;
        const uint32_t from = w.now();
        w.apply({.kind = Command::Build, .player = 1, .units = {crew(w, 1)[0]}, .at = at, .type = Type::StoragePit});
        CHECK((k == 1) == std::any_of(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == Event::Denied && e.value == static_cast<int>(Deny::Frozen); }));
        const Id pit = first(w, Type::StoragePit, 1)->id;
        while (w.now() < from + 6000 && !w.find(pit)->built()) {
            w.tick();
            if (k == 1) for (uint16_t& s : const_cast<Ground&>(w.ground()).snow) s = 600;                      // it will not thaw
        }
        CHECK(w.find(pit)->built());
        took[k] = static_cast<int>(w.now() - from);
    }
    std::printf("  soft %d, frozen %d, thawed %d ticks\n", took[0], took[1], took[2]);
    CHECK(took[1] > took[0] * 5 / 2 && took[2] < took[0] * 5 / 4);
}

// Meat in a pit keeps, and thieves do not find it.
static void pitsKeepMeat() {
    int left[2] = {};
    for (int k = 0; k < 2; ++k) {
        World w(4);
        calm(w);
        rich(w, 1);
        const Vec2 at = meadow(w, 1, 5) + Vec2{2.5_fx, 2.5_fx};
        if (k) {
            w.apply({.kind = Command::Build, .player = 1, .units = crew(w, 1), .at = at, .type = Type::StoragePit});
            work(w, 2000, [&] { return count(w, Type::StoragePit, true) == 1; });
            CHECK(count(w, Type::StoragePit, true) == 1);
        } else work(w, 600);
        for (const Entity& e : w.entities()) if (e.type == Type::Hearth && e.owner == 1) change(e).fuel = 0;        // nobody cooks
        Player& pl = const_cast<Player&>(w.player(1));
        pl.wood = 0;
        pl.parts.bone = 0;
        pl.raw = kPitMeat;
        CHECK(w.cold(1) == (k ? kPitMeat : 0));
        work(w, 3000);
        left[k] = pl.raw;
    }
    std::printf("  of %d pieces %d are left in the open, %d in the pit\n", kPitMeat, left[0], left[1]);
    CHECK(left[1] > left[0] + 15 && left[1] > kPitMeat * 3 / 4);

    // Fires do not cook overnight what lies in a pit: half of it would be stale by morning.
    for (int k = 0; k < 2; ++k) {
        World w(4);
        calm(w);
        rich(w, 1);
        if (k) {
            w.apply({.kind = Command::Build, .player = 1, .units = crew(w, 1), .at = meadow(w, 1, 5) + Vec2{2.5_fx, 2.5_fx}, .type = Type::StoragePit});
            work(w, 2000, [&] { return count(w, Type::StoragePit, true) == 1; });
        }
        work(w, kDayTicks, [&] { return w.dayTick() == kMealtime; });
        w.tick();
        Player& pl = const_cast<Player&>(w.player(1));
        pl.food = 0;
        pl.raw = kPitMeat;
        work(w, kDayTicks, [&] { return w.dayTick() == kMorning; });
        w.tick();
        left[k] = pl.raw + pl.food;
    }
    std::printf("  overnight beside a fire: %d are left, with a pit %d\n", left[0], left[1]);
    CHECK(left[1] > left[0] + 10 && left[1] > kPitMeat * 3 / 4);
}

static Id dug(World& w, Type t, Vec2 at, const std::vector<Id>& by) {
    w.apply({.kind = Command::Build, .player = 1, .units = by, .at = at, .type = t});
    const Entity* site = first(w, t, 1, [&](const Entity& e) { return distance(e.pos, at) < 1; });
    CHECK(site);
    const Id id = site ? site->id : Id{};
    work(w, 6000, [&] { return w.find(id)->built(); });
    CHECK(site && w.find(id)->built());
    work(w, 5);
    return id;
}

// Between hot stones the same meat feeds more people, and by the time they sit down it is ready.
static void stonesRoast() {
    for (int meat : {kRoast * 2, 20, 0}) {
        World w(4);
        calm(w);
        rich(w, 1);
        const Id pit = dug(w, Type::RoastPit, meadow(w, 1, 5) + Vec2{2.5_fx, 2.5_fx}, crew(w, 1));
        Player& pl = const_cast<Player&>(w.player(1));
        work(w, kDayTicks, [&] { return w.dayTick() == kStoke - 1; });
        const int wants = w.mealFor(1), wood = pl.wood;
        pl.owed = 0;
        pl.food = wants;                // the hearth has nothing to cook
        pl.raw = meat;
        w.tick();
        CHECK(w.find(pit)->lit() == (meat > 0) && pl.wood <= wood - (meat ? kRoastWood : 0));
        work(w, kDayTicks, [&] { pl.food = wants; pl.raw = meat; return w.dayTick() == kBury - 1; });
        pl.food = 0;
        w.tick();
        const int under = w.roasting(1);
        CHECK(!w.find(pit)->lit() && under <= std::min(meat, kRoast) && roasted(under) <= wants + 1 && (under == std::min(meat, kRoast) || roasted(under) >= wants));
        pl.food = pl.raw = 0;
        int out = 0;
        for (int i = 0; i < kDayTicks && w.dayTick() != kMealtime - 5; ++i) {
            w.clearEvents();
            w.tick();
            for (const Event& e : w.events()) if (e.kind == Event::Unearthed) { CHECK(e.who == pit); out += e.value; }
        }
        std::printf("  %d raw, a meal of %d: %d went in and %d came out\n", meat, wants, under, out);
        CHECK(out == roasted(under) && pl.food >= out && !w.roasting(1));
    }
}

// A running deer falls in, whoever goes the round finishes it, brings the meat home and covers the pit again.
static void trapsCatch() {
    World w(2);
    calm(w);
    rich(w, 1);
    const Vec2 at = meadow(w, 1, 9, 12) + Vec2{4.5_fx, 4.5_fx};
    const std::vector<Id> all = crew(w, 1);
    const Id pit = dug(w, Type::TrapPit, at, {all[0]});
    CHECK(w.find(all[0])->task == Task::Gather && w.find(all[0])->lastWork == Type::Snare);
    w.apply({.kind = Command::Move, .player = 1, .units = {all[0]}, .at = first(w, Type::Hearth, 1)->pos + Vec2{0, 4}});
    work(w, 400);
    Setup{w}.herd(Type::Deer, at + Vec2{-4, 0}, 1);
    Entity* deer = first(w, Type::Deer, 0);
    CHECK(deer);
    if (!deer) return;
    const Id prey = deer->id;
    deer->pos = deer->prev = at + Vec2{-3, 0};
    deer->task = Task::Flee;
    deer->path = {at + Vec2{4, 0}};
    deer->step = 0;
    w.clearEvents();
    work(w, 60);
    CHECK(w.find(prey) && w.find(prey)->trapped && w.find(pit)->amount == 1);
    CHECK(std::any_of(w.events().begin(), w.events().end(), [&](const Event& e) { return e.kind == Event::Pitfall && e.target == prey; }));
    const Vec2 down = w.find(prey)->pos;
    work(w, 200);
    CHECK(w.find(prey)->pos == down);
    w.apply({.kind = Command::Target, .player = 1, .units = {all[0]}, .target = pit});
    int home = 0;
    for (int i = 0; i < 6000 && (w.find(pit)->amount || !home); ++i) {
        w.tick();
        for (const Event& e : w.events()) home += e.kind == Event::Deposit && e.type == Type::Carcass ? e.value : 0;
        w.clearEvents();
    }
    std::printf("  %d meat brought home, the pit is %s\n", home, w.find(pit)->amount ? "open" : "covered again");
    CHECK(home > 20 && !w.find(pit)->amount);
    CHECK(w.find(all[0])->lastWork == Type::Snare);
    // With one pit there is nothing to go round, but nobody stands beside it either: no deer would come.
    int away = 0;
    for (int i = 0; i < 2000; ++i) { w.tick(); away += distance(w.find(all[0])->pos, at) > 3; }
    std::printf("  between the rounds out of the way %d%% of the time\n", away / 20);
    CHECK(away > 1200 && w.find(all[0])->task == Task::Gather);

    // One's own people walk over it, raiders do not.
    Entity& raider = *first(w, Type::Hunter, 2);
    raider.pos = raider.prev = at + Vec2{-2, 0};
    raider.task = Task::Move;
    raider.path = {at + Vec2{3, 0}};
    raider.step = 0;
    work(w, 60);
    CHECK(raider.trapped);
    work(w, 9 * kTicksPerSecond);
    CHECK(!raider.trapped && raider.hp < def(Type::Hunter).hp);
}

// Deer and wolves do not get through a fence, people and lions do, and a bear walks right over it.
static void fencesSort() {
    World w(3);
    calm(w);
    rich(w, 1);
    const Vec2 at = meadow(w, 1, 9, 10);
    const Tile c = tileOf(at);
    const std::vector<Id> all = crew(w, 1);
    auto side = [&](Vec2 a, Vec2 b) { w.apply({.kind = Command::Build, .player = 1, .units = all, .at = at + a, .type = Type::Fence, .to = at + b}); };
    side({1.5_fx, 1.5_fx}, {7.5_fx, 1.5_fx});
    side({7.5_fx, 2.5_fx}, {7.5_fx, 7.5_fx});
    side({6.5_fx, 7.5_fx}, {1.5_fx, 7.5_fx});
    side({1.5_fx, 6.5_fx}, {1.5_fx, 2.5_fx});
    CHECK(count(w, Type::Fence) == 24);
    work(w, 6000, [&] { return count(w, Type::Fence, true) == 24; });
    CHECK(count(w, Type::Fence, true) == 24);
    work(w, 40);
    const Vec2 in = center({c.x + 4, c.y + 4}), out = first(w, Type::Hearth, 1)->pos + Vec2{0, 3};
    CHECK(!w.reachable(in, out, Gait::Herd) && w.reachable(in, out, Gait::First) && w.reachable(in, out, Gait::Second) && w.reachable(in, out, Gait::Great));
    for (const Id id : all) w.apply({.kind = Command::Move, .player = 1, .units = {id}, .at = out});
    Setup{w}.herd(Type::Deer, in, 1);
    Entity* deer = first(w, Type::Deer, 0);
    CHECK(deer);
    if (deer) deer->pos = deer->prev = deer->home = in;
    const Id prey = deer ? deer->id : Id{};
    work(w, 1500);
    CHECK(w.find(prey) && std::abs(tileOf(w.find(prey)->pos).x - c.x - 4) < 3 && std::abs(tileOf(w.find(prey)->pos).y - c.y - 4) < 3);
    // One of us climbs in.
    w.apply({.kind = Command::Move, .player = 1, .units = {all[0]}, .at = center({c.x + 5, c.y + 5})});
    work(w, 1500, [&] { return distance(w.find(all[0])->pos, center({c.x + 5, c.y + 5})) < 1; });
    CHECK(distance(w.find(all[0])->pos, center({c.x + 5, c.y + 5})) < 1);
    CHECK(count(w, Type::Fence, true) == 24);
    Setup{w}.herd(Type::Bear, at + Vec2{4, -2}, 1);
    Entity* bear = first(w, Type::Bear, 0);
    CHECK(bear);
    if (!bear) return;
    bear->pos = bear->prev = at + Vec2{4.5_fx, 0.5_fx};
    bear->task = Task::Move;
    bear->path = {in};
    bear->step = 0;
    work(w, 300);
    CHECK(count(w, Type::Fence, true) == 23);
}

// Nobody but its owners gets into a palisade; a gate is for friends as well; raiders have to break it.
static int stormed = 0;
static bool ring(uint64_t seed) {
    World w(seed);
    calm(w);
    rich(w, 1);
    rich(w, 2);
    const Vec2 home = first(w, Type::Hearth, 1)->pos;
    const std::vector<Id> all = crew(w, 1);
    // Straight up: a ring round the hearth, wherever there is room for it.
    const int r = 6;
    const Tile h = tileOf(home);
    for (int y = -r - 2; y <= r + 2; ++y) for (int x = -r - 2; x <= r + 2; ++x) {
        const Entity* o = w.occupantOf({h.x + x, h.y + y});
        if (o && o->type != Type::Hearth && (std::max(std::abs(x), std::abs(y)) == r || (std::abs(x) < 2 && y > r))) { change(*o).hp = 0; Setup{w}.clear({h.x + x, h.y + y}); }     // nor before the gate
    }
    const Vec2 c = center(h), in = c + Vec2{0, 3}, out = c + Vec2{0, r + 2};
    work(w, 40);
    if (!w.reachable(in, out)) return false;
    auto side = [&](Vec2 a, Vec2 b) { w.apply({.kind = Command::Build, .player = 1, .units = all, .at = c + a, .type = Type::Palisade, .to = c + b}); };
    side({-r, -r}, {r, -r});
    side({r, -r + 1}, {r, r});
    side({r - 1, r}, {-r, r});
    side({-r, r - 1}, {-r, -r + 1});
    std::printf("  %d of %d pieces\n", count(w, Type::Palisade), 8 * r);
    for (const Entity& e : w.entities()) if (e.type == Type::Palisade) change(e).progress = def(Type::Palisade).makeTicks, change(e).hp = def(Type::Palisade).hp;
    work(w, 40);
    if (count(w, Type::Palisade) != 8 * r) return false;            // water or rock in the way
    CHECK(w.reachable(in, out, Gait::First) && !w.reachable(in, out, Gait::Second) && !w.reachable(in, out, Gait::Great) && !w.reachable(in, out, Gait::Herd));
    w.apply({.kind = Command::Build, .player = 1, .units = {all[0]}, .at = c + Vec2{0, r}, .type = Type::Gate});
    CHECK(count(w, Type::Gate) == 1 && count(w, Type::Palisade) == 8 * r - 1);
    for (const Entity& e : w.entities()) if (e.type == Type::Gate) change(e).progress = def(Type::Gate).makeTicks, change(e).hp = def(Type::Gate).hp;
    work(w, 40);
    CHECK(!w.reachable(in, out, Gait::Second));
    // The wall knows whether it is closed, and if not, how one gets round it.
    const Entity& post = *w.occupantOf({h.x + r, h.y});
    CHECK(w.wayRound(post) && w.wayRound(post)->empty());
    const Tile hole{h.x - r, h.y - 1};
    Entity& gone = change(*w.occupantOf(hole));
    gone.progress = 0;
    const auto way = w.wayRound(post);
    CHECK(way && std::count(way->begin(), way->end(), hole) == 1);
    gone.progress = def(Type::Palisade).makeTicks;
    const_cast<Player&>(w.player(1)).friends = true;
    work(w, 40);
    CHECK(w.reachable(in, out, Gait::Second) && !w.reachable(in, out, Gait::Great));
    const_cast<Player&>(w.player(1)).friends = false;
    work(w, 40);

    // Raiders at the wall.
    Setup{w}.herd(Type::Hunter, out + Vec2{0, 4}, 5, 2);
    std::vector<Id> band;
    for (const Entity& e : w.entities()) if (e.type == Type::Hunter && e.owner == 2 && distance(e.pos, out) < 10) band.push_back(e.id);
    CHECK(band.size() == 5);
    for (const Entity& e : w.entities()) if (e.owner == 1 && isHuman(e.type)) change(e).pos = change(e).prev = c + Vec2{0, 3}, change(e).task = Task::Rest;
    w.apply({.kind = Command::AttackMove, .player = 2, .units = band, .at = home + Vec2{0, 2}});
    bool broken = false;
    int inside = 0;
    for (int i = 0; i < 6000 && !inside; ++i) {
        w.tick();
        for (const Event& e : w.events()) broken |= e.kind == Event::Breached;
        w.clearEvents();
        for (const Id id : band) if (const Entity* e = w.find(id)) inside += std::max(abs(e->pos.x - c.x), abs(e->pos.y - c.y)) < Fixed(r) - 1;
        CHECK(!inside || broken);
        if (inside) std::printf("  they were in after %d s\n", i / kTicksPerSecond);
    }
    stormed += broken && inside;                                    // five spears against a whole tribe: now and then they are driven off
    return true;
}
static void palisadesHold() {
    int rings = 0;
    for (uint64_t seed = 1; seed <= 20 && rings < 3; ++seed) rings += ring(seed);
    CHECK(rings == 3 && stormed >= 2);
}

// An order given straight after loading has to do what it would have done without saving.
static void savedPitsCount() {
    World w(3);
    calm(w);
    rich(w, 1);
    const Vec2 at = meadow(w, 1, 10) + Vec2{0.5_fx, 0.5_fx};
    auto pit = [&](World& in, int k) { in.apply({.kind = Command::Build, .player = 1, .units = crew(w, 1), .at = at + Vec2{Fixed(k % 4 * 2), Fixed(k / 4 * 2)}, .type = Type::TrapPit}); };
    for (int k = 0; k < kTrapPits; ++k) pit(w, k);
    w.tick();
    CHECK(count(w, Type::TrapPit) == kTrapPits);
    std::optional<World> again = World::load(w.save());
    CHECK(again.has_value());
    if (!again) return;
    pit(w, kTrapPits);
    pit(*again, kTrapPits);
    CHECK(count(w, Type::TrapPit) == kTrapPits && count(*again, Type::TrapPit) == kTrapPits);
    CHECK(w.checksum() == again->checksum());
}

// The ground is level, its site goes, and in the same moment a child is born to the other tribe in the very same place in memory.
// Listed twice, it once stopped the world for good.
static void nobodyIsListedTwice() {
    World w(3);
    calm(w);
    rich(w, 1);
    rich(w, 2);
    const_cast<Player&>(w.player(1)).tech[static_cast<size_t>(Tech::BonePicks)] = false;
    const Vec2 at = meadow(w, 1, 6) + Vec2{2.5_fx, 2.5_fx};
    const Id fence = dug(w, Type::Fence, at, {crew(w, 1)[0]});       // something to clear away
    CHECK(w.find(fence));
    Entity& hearth = *first(w, Type::Hearth, 2);
    w.apply({.kind = Command::Train, .player = 2, .units = {hearth.id}, .type = Type::Gatherer});
    CHECK(hearth.queue.size() == 1);
    w.apply({.kind = Command::Build, .player = 1, .units = {crew(w, 1)[0]}, .at = at, .type = Type::Level, .to = at});
    const Entity* site = first(w, Type::Level, 1);
    CHECK(site);
    if (!site || hearth.queue.empty()) return;
    const Id id = site->id;
    int met = 0;
    for (int i = 0; i < 4000 && !met; ++i) {
        const Entity* s = w.find(id);
        if (!s) break;
        Entity* fire = first(w, Type::Hearth, 2);
        fire->fuel = 20;
        fire->queue.front().ticks = s->progress + 1 >= def(Type::Level).makeTicks ? def(Type::Gatherer).makeTicks : 0;
        w.tick();
        for (const Event& e : w.events()) met += e.kind == Event::Born && e.player == 2 && !w.find(id);
        w.clearEvents();
    }
    CHECK(met == 1);
    work(w, 100);
}

// Any orders at all, good or senseless, in and beyond the valley: nothing breaks, nothing hangs, and the books agree with the land.
static void anyOrdersWillDo() {
    constexpr Type kinds[] = {Type::StoragePit, Type::TrapPit, Type::RoastPit, Type::EarthHouse, Type::Fence, Type::Palisade, Type::Gate, Type::Ditch, Type::Level, Type::Level, Type::Hut, Type::Snare};
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        World w(seed);
        Bot a(1, false), b(2, false);
        Rng rng(static_cast<uint32_t>(seed) * 77);
        int orders = 0;
        for (int i = 0; i < 2 * kDayTicks; ++i) {
            a.think(w);
            b.think(w);
            if (i % 3000 == 0) rich(w, 1), rich(w, 2);
            if (rng.range(0, 59) == 0) {
                const int p = rng.range(1, 2), far = rng.range(0, 3) ? 14 : 130;
                const Entity* hearth = first(w, Type::Hearth, p);
                const std::vector<Id> all = crew(w, p);
                Command c{.kind = Command::Build, .player = static_cast<uint8_t>(p), .at = hearth ? hearth->pos : Vec2{64, 64}};
                for (int k = 0; k < 3 && !all.empty(); ++k) c.units.push_back(all[static_cast<size_t>(rng.range(0, static_cast<int>(all.size()) - 1))]);
                c.type = kinds[rng.range(0, static_cast<int>(std::size(kinds)) - 1)];
                c.at.x += rng.range(-far, far);
                c.at.y += rng.range(-far, far);
                c.to = c.at;
                c.to.x += rng.range(-15, 15);
                c.to.y += rng.range(-15, 15);
                w.apply(c);
                ++orders;
            }
            w.tick();
            w.clearEvents();
            if (i % 200) continue;
            for (const Entity& e : w.entities()) {
                if (e.type == Type::None || !isBuilding(e.type)) continue;
                const Tile c = World::cornerFor(e.type, e.pos);
                for (int k = 0, n = def(e.type).footprint; k < n * n; ++k) CHECK(w.occupantOf({c.x + k % n, c.y + k / n}) == &e);
            }
            bool agree = true;
            for (int y = 0; y <= Map::N; ++y)
                for (int x = 0; x <= Map::N; ++x) agree &= abs(w.map().vertex(x, y) - w.map().wild(x, y) - Fixed::ratio(w.ground().dug[static_cast<size_t>(y * (Map::N + 1) + x)], 100)) < 0.01_fx;
            CHECK(agree);
        }
        std::printf("  seed %llu: %d orders\n", static_cast<unsigned long long>(seed), orders);
    }
}

int main(int argc, char** argv) {
    const std::pair<const char*, void (*)()> tests[] = {
        {"terraces", roofsStandLevel}, {"ditches", ditchesStay}, {"frost", frostIsHard}, {"pits", pitsKeepMeat}, {"roasting", stonesRoast}, {"traps", trapsCatch}, {"fences", fencesSort}, {"palisades", palisadesHold}, {"loading", savedPitsCount}, {"listing", nobodyIsListedTwice}, {"nonsense", anyOrdersWillDo}};
    for (const auto& [name, fn] : tests) {
        if (argc > 1 && std::string(argv[1]) != name) continue;
        std::printf("%s\n", name);
        fn();
    }
    std::printf(failures ? "%d check(s) failed\n" : "all good\n", failures);
    return failures ? 1 : 0;
}
