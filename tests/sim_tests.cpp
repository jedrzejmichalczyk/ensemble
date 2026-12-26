#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include "../tools/leader.h"
#include "sim/journal.h"
#include "sim/setup.h"
#include "sim/world.h"

using namespace sim;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static const Entity* first(const World& w, Type t, int owner, std::function<bool(const Entity&)> pred = {}) {
    for (const Entity& e : w.entities())
        if (e.type == t && e.owner == owner && (!pred || pred(e))) return &e;
    return nullptr;
}
static const Entity* closest(const World& w, Type t, Vec2 to) {
    const Entity* best = nullptr;
    for (const Entity& e : w.entities())
        if (e.type == t && (!best || distance(e.pos, to) < distance(best->pos, to))) best = &e;
    return best;
}
static Command order(int player, Command::Kind k, Id who) {
    Command c;
    c.kind = k;
    c.player = static_cast<uint8_t>(player);
    c.units = {who};
    return c;
}

static void fixedPoint() {
    CHECK(sqrt(Fixed(16384)) == Fixed(128));
    CHECK(length({3, 4}) == Fixed(5));
    CHECK((2.5_fx * -2) == Fixed(-5));
    CHECK((-0.5_fx).floor() == -1);
    CHECK(distance({0, 0}, {128, 128}) > Fixed(181) && distance({0, 0}, {128, 128}) < Fixed(182));
}

// Two chieftains, whole match, twice: every checksum along the way must agree.
static void sameSeedSameWorld() {
    auto run = [](uint64_t seed) {
        World w(seed);
        Bot a(1), b(2);
        std::vector<uint64_t> sums;
        for (int i = 0; i < 6000; ++i) {
            a.think(w);
            b.think(w);
            w.tick();
            w.clearEvents();
            if (i % 500 == 0) sums.push_back(w.checksum());
        }
        return sums;
    };
    const auto one = run(11);
    CHECK(one == run(11));
    CHECK(one != run(12));
    std::printf("  checksum after 6000 ticks: %016llx\n", static_cast<unsigned long long>(one.back()));
    // Through winter and raids as well; CI compares these numbers between compilers.
    World w(2);
    Bot a(1), b(2);
    for (int i = 0; i < 50000; ++i) { a.think(w); b.think(w); w.tick(); w.clearEvents(); }
    std::printf("  checksum after 50000 ticks: %016llx\n", static_cast<unsigned long long>(w.checksum()));
    // And over the mountains, with storms, slips and falls: several lands, folded into one number.
    uint64_t trips = 0;
    for (const uint64_t seed : {1, 2, 3, 4, 5, 6}) {
        World m(seed, Land::Crossing);
        Leader leader = kLeaders[seed % 2 ? 0 : 5];
        for (int i = 0; i < 9000; ++i) { leader.think(m); m.tick(); m.clearEvents(); }
        trips = trips * 1099511628211ULL + m.checksum();
    }
    std::printf("  checksum after 6 crossings: %016llx\n", static_cast<unsigned long long>(trips));
}

static void treesFallThenYieldWood() {
    World w(5);
    const Id g = first(w, Type::Gatherer, 1)->id;
    const Id tree = closest(w, Type::Tree, w.find(g)->pos)->id;
    Command c = order(1, Command::Target, g);
    c.target = tree;
    w.apply(c);
    int cracks = 0, lands = 0, strokesBefore = 0;
    for (int i = 0; i < 2400 && !w.player(1).gathered[1]; ++i) {
        w.tick();
        for (const Event& e : w.events()) {
            cracks += e.kind == Event::TreeCracks;
            lands += e.kind == Event::TreeLands;
            if (e.kind == Event::Strike && !cracks) ++strokesBefore;
        }
        if (!cracks) CHECK(w.find(g)->cargo == 0);  // no wood from a standing tree
        w.clearEvents();
    }
    CHECK(cracks == 1);
    CHECK(lands == 1);
    CHECK(strokesBefore == kFellStrokes);
    CHECK(w.player(1).gathered[1] == 10);
}

static void fishersStrikeAndSometimesMiss() {
    World w(5);
    const Id g = first(w, Type::Gatherer, 1)->id;
    Command c = order(1, Command::Target, g);
    c.target = closest(w, Type::Shoal, w.find(g)->pos)->id;
    w.apply(c);
    int caught = 0, missed = 0;
    for (int i = 0; i < 6000; ++i) {
        w.tick();
        for (const Event& e : w.events()) {
            if (e.who != g) continue;
            caught += e.kind == Event::FishCaught;
            missed += e.kind == Event::FishMissed;
        }
        w.clearEvents();
    }
    CHECK(caught > 5);
    CHECK(missed > 0);
    CHECK(w.player(1).gathered[0] >= 20);
}

static void huntingTurnsPreyIntoMeat() {
    World w(4);  // no den between the camp and the nearest deer
    const Entity* h = first(w, Type::Gatherer, 1);
    const Id g = h->id, deer = closest(w, Type::Deer, h->pos)->id;
    Command c = order(1, Command::Target, g);
    c.target = deer;
    w.apply(c);
    bool carcass = false;
    for (int i = 0; i < 6000 && !w.player(1).gathered[0]; ++i) {
        w.tick();
        w.clearEvents();
        if (const Entity* d = w.find(deer)) carcass |= d->type == Type::Carcass && d->was == Type::Deer;
    }
    CHECK(carcass);
    CHECK(w.player(1).gathered[0] > 0);
}

static void buildingCostsAndHouses() {
    World w(5);
    const Entity* fire = first(w, Type::Hearth, 1);
    const Id g = first(w, Type::Gatherer, 1)->id;
    const int cap = w.player(1).popCap, wood = w.player(1).wood;
    Command c = order(1, Command::Build, g);
    c.type = Type::Hut;
    c.at = fire->pos;  // on top of the fire: refused, nothing spent
    w.apply(c);
    CHECK(w.player(1).wood == wood);
    CHECK(!w.events().empty() && w.events().back().kind == Event::Denied);
    for (int r = 3; r < 9 && w.player(1).wood == wood; ++r) {
        c.at = first(w, Type::Hearth, 1)->pos + Vec2{0, r};
        w.apply(c);
    }
    CHECK(w.player(1).wood == wood - def(Type::Hut).cost.wood);
    for (int i = 0; i < 1200; ++i) w.tick();
    CHECK(w.player(1).popCap == cap + 4);
    const Entity* hut = first(w, Type::Hut, 1);
    CHECK(hut && hut->hp == def(Type::Hut).hp);
}

// Issue #1: losing someone has to matter, and a fallen person can be saved if others come quickly.
static void theFallenCanBeSavedOrMourned() {
    int buried = 0;
    for (int round = 0; round < 8; ++round) {       // four valleys: with company somebody is always there in time, alone only luck helps
        const bool alone = round % 2;
        World w(static_cast<uint64_t>(6 + round / 2));
        Id victim, beast;
        // March one person into the nearest bear, with or without the others alongside.
        const Entity* bear = closest(w, Type::Bear, center(w.map().start[1]));
        CHECK(bear != nullptr);
        if (!bear) return;
        beast = bear->id;
        std::vector<Id> all;
        for (const Entity& e : w.entities())
            if (e.owner == 1 && isHuman(e.type)) all.push_back(e.id);
        victim = all[0];
        const uint16_t name = w.find(victim)->name;
        Command c = order(1, Command::Move, victim);
        if (!alone) c.units = all;
        c.at = bear->pos;
        w.apply(c);
        if (alone) {  // the others are too far off to come running
            const Vec2 camp = center(w.map().start[1]);
            Command off{.kind = Command::Move, .player = 1, .units = {all.begin() + 1, all.end()}, .at = camp + normalize(camp - bear->pos) * 22};
            w.apply(off);
        }
        bool downed = false, saved = false, died = false;
        int stopped = 0;
        for (int i = 0; i < 9000 && !died && !saved; ++i) {
            if (i % 200 == 0 && !downed && w.find(beast)) { c.at = w.find(beast)->pos; w.apply(c); }
            w.tick();
            for (const Event& e : w.events()) {
                downed |= e.kind == Event::Downed && e.player == 1;
                saved |= e.kind == Event::Saved && e.player == 1;
                died |= e.kind == Event::Death && e.player == 1;
            }
            // Stand still once somebody is down, so that the others are free to help.
            if (downed && !stopped++) { Command s = c; s.kind = Command::Stop; w.apply(s); }
            w.clearEvents();
        }
        CHECK(downed);
        CHECK(alone || saved);
        if (alone && died) {
            ++buried;
            CHECK(w.player(1).grief > 0);
            CHECK(w.player(1).fallen.size() == 1 && w.player(1).lives[static_cast<size_t>(w.player(1).fallen[0])].name == name);
            const Entity* cairn = first(w, Type::Grave, 1);
            CHECK(cairn && cairn->name == name);
        }
    }
    CHECK(buried >= 2);
}

// Issue #2: without wood the fire dies, and without fire the night kills.
static void fireKeepsPeopleAlive() {
    World w(5);
    bool out = false, freezing = false;
    int cold = kWarm;
    for (int i = 0; i < kDayTicks * 5 && !freezing; ++i) {
        w.tick();
        for (const Event& e : w.events()) {
            out |= e.kind == Event::FireOut && e.player == 1;
            freezing |= e.kind == Event::Freezing && e.player == 1;
        }
        if (!out)
            for (const Entity& e : w.entities())
                if (isHuman(e.type) && e.owner == 1) cold = std::min(cold, e.warmth);
        w.clearEvents();
    }
    CHECK(cold > kWarm / 2);  // comfortable for as long as it burned
    CHECK(out);
    CHECK(freezing);
}

static void meatMustBeCooked() {
    int brought = 0, cooked = 0;  // a bear may spoil any one hunt, so ask several valleys
    for (uint64_t seed = 1; seed <= 10; ++seed) {
        World w(seed);
        Command c = order(1, Command::Target, first(w, Type::Gatherer, 1)->id);
        c.target = closest(w, Type::Deer, w.find(c.units[0])->pos)->id;
        w.apply(c);
        int raw = 0, least = w.player(1).food;
        bool rose = false;
        for (int i = 0; i < 4000 && !rose; ++i) {
            w.tick();
            const Player& p = w.player(1);
            if (!raw) CHECK(p.food <= least);  // nothing to eat comes from anywhere else
            rose = raw && p.food > least;
            least = std::min(least, p.food);
            raw = std::max(raw, p.raw);
            w.clearEvents();
        }
        brought += raw > 0;
        cooked += rose;
    }
    std::printf("  %d of 10 brought meat, %d cooked it\n", brought, cooked);
    CHECK(brought >= 6);
    CHECK(cooked == brought);
}

static void childrenGrowUpAndGrownUpsLearn() {
    World w(5);
    Command c = order(1, Command::Train, first(w, Type::Hearth, 1)->id);
    c.type = Type::Gatherer;
    w.apply(c);
    Id kid;
    for (int i = 0; i < 2000 && !kid; ++i) {
        w.tick();
        for (const Event& e : w.events()) if (e.kind == Event::Born) kid = e.who;
        w.clearEvents();
    }
    CHECK(kid);
    if (!kid) return;
    CHECK(w.child(*w.find(kid)));
    c = order(1, Command::Target, kid);
    c.target = closest(w, Type::Bear, w.find(kid)->pos)->id;
    w.apply(c);
    CHECK(w.find(kid)->task != Task::Attack);
    for (int i = 0; i < kChildTicks; ++i) w.tick();
    CHECK(w.find(kid) && !w.child(*w.find(kid)));
}

// A walker used to be held up forever by an idle neighbour standing in the way.
static void idlePeopleMakeWay() {
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        World w(seed);
        std::vector<Id> all;
        for (const Entity& e : w.entities())
            if (e.owner == 1 && e.type == Type::Gatherer) all.push_back(e.id);
        Command c = order(1, Command::Build, all[0]);
        c.type = Type::Hut;
        const int wood = w.player(1).wood;
        for (int r = 3; r < 9 && w.player(1).wood == wood; ++r) {
            c.at = first(w, Type::Hearth, 1)->pos + Vec2{0, r};
            w.apply(c);
        }
        for (int i = 0; i < 700; ++i) w.tick();
        const Entity* hut = first(w, Type::Hut, 1);
        CHECK(hut && hut->built());
    }
}

static void ordersFromTheWrongPlayerAreIgnored() {
    World w(5);
    const Entity* theirs = first(w, Type::Gatherer, 2);
    const Vec2 at = theirs->pos;
    const Id id = theirs->id;
    Command c = order(1, Command::Move, id);
    c.at = at + Vec2{5, 0};
    w.apply(c);
    CHECK(w.find(id)->task == Task::Idle);
    c = order(1, Command::Train, first(w, Type::Hearth, 2)->id);
    c.type = Type::Gatherer;
    w.apply(c);
    CHECK(first(w, Type::Hearth, 2)->queue.empty());
    c.units = {Id{0xDEADBEEF}};  // stale or forged handles must be harmless
    c.target = Id{0xFFFFFFFF};
    for (auto k : {Command::Move, Command::Target, Command::Build, Command::Train, Command::Research, Command::CancelJob, Command::Rally, Command::Stop, Command::Rest}) {
        c.kind = k;
        w.apply(c);
    }
}

static void peopleNeverStandInWalls() {
    World w(21);
    Bot a(1, false), b(2, false);
    int stuckInside = 0;
    for (int i = 0; i < 5000; ++i) {
        a.think(w);
        b.think(w);
        w.tick();
        w.clearEvents();
        for (const Entity& e : w.entities())
            if (isHuman(e.type) && !w.map().passableGround(tileOf(e.pos))) ++stuckInside;
    }
    CHECK(stuckInside == 0);
}

// Every map we hand out must let a sensible tribe live through its first year, and offer a way to the Tool Age.
// One long lake, and both tribes live by it: there is fish on either side, one can wade in almost anywhere, and across at the fords. Round it lies open land.
static void theLakeIsForEverybody() {
    int trees = 0, water = 0, shallow = 0, forded = 0;
    for (uint64_t seed = 1; seed <= 24; ++seed) {
        World w(seed);
        w.tick();
        const Map& m = w.map();
        for (int y = 0; y < Map::N; ++y)
            for (int x = 0; x < Map::N; ++x) water += m.water({x, y}), shallow += m.water({x, y}) && m.passableGround({x, y});
        for (int p = 1; p <= 2; ++p) {
            const Vec2 home = first(w, Type::Hearth, p)->pos, there = center(m.start[p]) + Vec2{0, 3};
            int fish = 0, beach = 0;
            for (const Entity& e : w.entities()) fish += e.type == Type::Shoal && distance(e.pos, home) < 21 && w.reachable(there, e);
            for (int y = -14; y <= 14; ++y)
                for (int x = -14; x <= 14; ++x)
                    if (const Tile t{m.start[p].x + x, m.start[p].y + y}; m.water(t) && w.walkable(t) && w.reachable(there, center(t))) ++beach;
            CHECK(fish >= 2 && beach >= 12);
        }
        for (const Entity& e : w.entities()) trees += e.type == Type::Tree;
        // Where one can wade across, the deep water falls into pieces.
        std::vector<char> seen(static_cast<size_t>(Map::N) * Map::N);
        const auto deep = [&](Tile t) { return Map::inside(t) && m.water(t) && !m.passableGround(t) && !seen[static_cast<size_t>(Map::idx(t))]; };
        int pieces = 0;
        for (int at = 0; at < Map::N * Map::N; ++at) {
            std::vector<Tile> open;
            const auto take = [&](Tile t) { if (deep(t)) seen[static_cast<size_t>(Map::idx(t))] = 1, open.push_back(t); };
            take({at % Map::N, at / Map::N});
            size_t size = 0;
            for (; size < open.size(); ++size) for (const Tile d : {Tile{1, 0}, Tile{-1, 0}, Tile{0, 1}, Tile{0, -1}}) take({open[size].x + d.x, open[size].y + d.y});
            pieces += size > 60;
        }
        forded += pieces > 1;
    }
    std::printf("  a valley has %d trees, %d tiles of water, and one can wade in %d of them; in %d of 24 there is a ford\n", trees / 24, water / 24, shallow / 24, forded);
    CHECK(trees / 24 < 1000 && water / 24 > 1100 && shallow / 24 > 350 && forded >= 20);
}

static uint64_t onlySeed = 0;
static void tribesThriveOnEveryMap() {
    for (uint64_t seed = onlySeed ? onlySeed : 1; seed <= (onlySeed ? onlySeed : 8); ++seed) {
        World w(seed);
        Bot a(1, false), b(2, false);
        int age = 0, hungry = 0;
        for (int i = 0; i < 66 * 60 * 20 && !(age & 1 && age & 2); ++i) {       // some need a second winter first, one in twenty until day 12
            a.think(w);
            b.think(w);
            w.tick();
            for (const Event& e : w.events()) {
                if (e.kind == Event::Researched && e.tech == Tech::ToolAge) age |= e.player;
                hungry += e.kind == Event::Hungry;
            }
            w.clearEvents();
        }
        const Player &p = w.player(1), &q = w.player(2);
        std::printf("  seed %llu: %2d:%02d  pop %d/%d  lost %zu/%zu  gathered F%d W%d S%d | F%d W%d S%d  hungry nights %d\n",
            static_cast<unsigned long long>(seed), w.now() / 1200, w.now() / 20 % 60, p.pop, q.pop, p.fallen.size(), q.fallen.size(),
            p.gathered[0], p.gathered[1], p.gathered[2], q.gathered[0], q.gathered[1], q.gathered[2], hungry);
        CHECK(age != 0);
        CHECK(p.alive && q.alive);
        CHECK(p.pop >= 8 && q.pop >= 8);
        CHECK(hungry <= 4);
    }
}

// A raider finds the camp empty, fills their arms and gets home with it; caught on the way, everything goes back.
static void raidersCarryOffLoot() {
    // Unhindered, a thief brings home a full load. With the band after them they lose it, or get away with less.
    // On some maps a beast gets the thief before anyone does; those say nothing about raids.
    int catches = 0, arrivals = 0;
    for (uint64_t seed = 1; seed <= 30 && (seed <= 12 || !catches); ++seed) for (const bool caught : {false, true}) {
        World w(seed);
        const Id thief = first(w, Type::Hunter, 2)->id;
        const Vec2 camp = first(w, Type::Hearth, 1)->pos, theirs = first(w, Type::Hearth, 2)->pos;
        Command away{.kind = Command::Move, .player = 1, .at = camp + normalize(camp - theirs) * 10};
        for (const Entity& e : w.entities()) if (isHuman(e.type) && e.owner == 1) away.units.push_back(e.id);
        w.apply(away);
        Command march = order(2, Command::AttackMove, thief);
        march.at = camp + Vec2{0, 3};
        w.apply(march);
        int robbed = 0, looted = 0, recovered = 0, there = 0;
        for (int i = 0; i < 7000 && !looted && !recovered && !w.find(thief)->downed(); ++i) {
            if (!robbed) there = w.player(1).eats() + w.player(1).raw;
            w.tick();
            for (const Event& e : w.events()) {
                if (e.kind == Event::Robbed && e.player == 1) ++robbed;
                if (e.kind == Event::Looted && e.player == 2) looted += e.value;
                if (e.kind == Event::Recovered && e.player == 1) recovered += e.value;
            }
            w.clearEvents();
            if (caught && robbed) {  // the band comes running
                Command chase = away;
                chase.kind = Command::Target;
                chase.target = thief;
                if (i % 40 == 0) w.apply(chase);
            }
        }
        std::printf("  robbed %d  brought home %d  recovered %d\n", robbed, looted, recovered);
        if (!robbed) continue;
        ++arrivals;
        CHECK(robbed == 1);
        if (!caught) CHECK((looted == kLoot || (looted > 0 && there < kLoot * 2)) && !recovered);      // supper is kept back, so of little a thief gets less
        else CHECK(recovered > 0 ? !looted : looted > 0 && looted < kLoot);
        catches += recovered > 0;
    }
    CHECK(arrivals >= 8 && catches > 0);
}

// Snow lies deep where nobody walks, is trodden down where people go to and fro, melts round a fire, and is gone in spring.
static void snowRemembersFeet() {
    World w(5);
    Bot chief(1, false);
    while (!(w.day() == 5 && w.dayTick() == kDayTicks / 2)) {
        chief.think(w);
        w.tick();
        w.clearEvents();
    }
    const Vec2 fire = first(w, Type::Hearth, 1)->pos;
    int deep = 0, trodden = 0, bare = 0;
    for (int i = 0; i < Map::N * Map::N; ++i) {
        const Tile t{i % Map::N, i / Map::N};
        const int s = w.ground().snow[static_cast<size_t>(i)];
        const Fixed d = distance(center(t), fire);
        deep += s > 700;
        trodden += s > 0 && s < 300 && d > 4 && d < 20;
        bare += !s && d < 3;
    }
    std::printf("  %d tiles of deep snow, %d trodden near the camp, %d bare by the fire\n", deep, trodden, bare);
    CHECK(deep > 5000 && trodden > 12 && bare > 15);
    while (w.day() < 7) { w.tick(); w.clearEvents(); }
    bool melted = true;     // but on the heights it stays
    for (int i = 0; i < Map::N * Map::N; ++i) {
        const Tile t{i % Map::N, i / Map::N};
        melted &= (w.map().height(t) > kSnowLine) == (w.ground().snow[static_cast<size_t>(i)] > 0) || abs(w.map().height(t) - kSnowLine) < 0.2_fx;
    }
    CHECK(melted);
}

// A fire laid in dry grass runs, goes out by itself, leaves ash that will not burn again, and does not take in snow.
static void fireRunsThroughDryGrass() {
    int took = 0, asked = 0, most = 0, scorched = 0;
    for (const uint64_t seed : {1, 3, 6, 7, 8}) {
        World w(seed);
        Bot chief(1, false);
        while (!(w.day() == 2 && w.dayTick() == kDayTicks * 45 / 100)) { chief.think(w); w.tick(); w.clearEvents(); }
        const Entity* h = first(w, Type::Gatherer, 1);
        Vec2 at;
        for (int i = 0; i < Map::N * Map::N; ++i)
            if (const Vec2 p = center({i % Map::N, i / Map::N}); w.dry(static_cast<size_t>(i)) && distance(p, h->pos) > 8 && distance(p, h->pos) < 24 && !w.occupantOf(tileOf(p))) at = p;
        Command c = order(1, Command::Kindle, h->id);
        c.at = at;
        w.apply(c);
        ++asked;
        bool lit = false;
        int ticks = 0;
        for (; ticks < 12000 && !(lit && w.burning().empty()); ++ticks) {
            w.tick();
            for (const Event& e : w.events()) {
                lit |= e.kind == Event::Kindled;
                scorched += e.cause == Cause::Fire && e.kind == Event::Downed;
            }
            w.clearEvents();
        }
        took += lit;
        int ash = 0;
        for (size_t i = 0; i < w.ground().ash.size(); ++i) if (w.ground().ash[i]) { ++ash; CHECK(!w.dry(i)); }
        most = std::max(most, ash);
        CHECK(w.burning().empty());
        CHECK(ash < Map::N * Map::N / 6);  // it never takes the whole valley
    }
    std::printf("  %d of %d fires laid, the largest took %d tiles, %d people overcome\n", took, asked, most, scorched);
    CHECK(took >= 3 && most > 40 && scorched <= 1);
    World w(3);
    while (w.day() < 5) { w.tick(); w.clearEvents(); }
    for (size_t i = 0; i < w.ground().snow.size(); ++i) if (w.dry(i)) { CHECK(!w.dry(i)); break; }
}

// A cave with a bear in front of it is the bear's. An empty one belongs to whoever moves in.
static void cavesAreHomes() {
    int seen = 0, denied = 0, claimed = 0;
    for (uint64_t seed = 1; seed <= 12 && (!denied || !claimed); ++seed) {
        World w(seed);
        for (const Entity& c : w.entities()) seen += c.type == Type::Cave;
        for (const bool wantEmpty : {false, true}) {
            const Entity* cave = first(w, Type::Cave, 0, [&](const Entity& e) { return w.denned(e) != wantEmpty && w.reachable(center(w.map().start[1]) + Vec2{0, 3}, e); });
            if (!cave || (wantEmpty ? claimed : denied)) continue;
            const Id id = cave->id, who = first(w, Type::Gatherer, 1)->id;
            const int cap = w.player(1).popCap;
            Command c = order(1, Command::Target, who);
            c.target = id;
            w.apply(c);
            for (int i = 0; i < 2600 && !w.find(id)->owner && w.find(who) && w.find(who)->task == Task::Build; ++i) {
                w.tick();
                for (const Event& e : w.events()) denied += e.kind == Event::Denied && e.value == static_cast<int>(Deny::Den);
                w.clearEvents();
            }
            if (w.find(id)->owner == 1) {
                CHECK(wantEmpty);
                for (int i = 0; i < 40; ++i) w.tick();
                CHECK(w.player(1).popCap == cap + def(Type::Cave).pop);
                ++claimed;
            }
        }
    }
    std::printf("  %d caves, turned away %d, moved in %d\n", seen, denied, claimed);
    CHECK(seen > 0 && denied > 0 && claimed > 0);
}

// Everything has its season, meat keeps only when it is dried or smoked, and lean meat alone makes people ill.
static void theFoodYear() {
    World w(3);
    auto& ents = const_cast<std::vector<Entity>&>(w.entities());
    Player& pl = const_cast<Player&>(w.player(1));
    auto until = [&](int day, int percent) { while (w.day() < day || w.dayTick() < kDayTicks / 100 * percent) { w.tick(); w.clearEvents(); } };
    int bushes = 0, hazels = 0, reeds = 0;
    for (const Entity& e : ents) { bushes += e.type == Type::BerryBush; hazels += e.type == Type::Hazel; reeds += e.type == Type::Reeds; }
    CHECK(bushes >= 12 && hazels >= 8 && reeds >= 8);
    CHECK(w.season() == Season::Summer && w.ripe(Type::BerryBush) && w.ripe(Type::Reeds) && !w.ripe(Type::Hazel));

    // Left lying, meat rots within a day or so. On a rack it becomes something else that does not.
    pl.raw = 200;
    pl.food = 1000;                                                 // the fire has nothing to do
    until(1, 70);
    const int left = pl.raw, dried = pl.dried;
    CHECK(pl.spoiled > 60 && dried <= 80);                           // the hunter may have brought more meanwhile
    const int gone = pl.spoiled;
    w.apply({.kind = Command::Build, .player = 1, .units = {first(w, Type::Gatherer, 1)->id}, .at = [&] {
        const Vec2 h = center(w.map().start[1]);
        for (int r = 3; r < 9; ++r) for (int x = -r; x <= r; ++x) if (const Vec2 p = h + Vec2{Fixed(x), Fixed(r)}; w.canPlace(1, Type::DryingRack, World::cornerFor(Type::DryingRack, p))) return p;
        return h;
    }(), .type = Type::DryingRack});
    until(2, 30);
    CHECK(first(w, Type::DryingRack, 1) && first(w, Type::DryingRack, 1)->built());
    for (const Entity& e : ents) if (e.owner == 1 && isHuman(e.type)) w.apply(order(1, Command::Stop, e.id));     // whoever built it would go picking berries now
    pl.raw = 60;
    const int before = pl.dried;
    pl.food = 1000;
    until(2, 60);
    CHECK(pl.dried > before + 25 && pl.raw < 30);
    std::printf("  of 200 raw %d rotted in a day, %d left; %d of 60 dried\n", gone, left, pl.dried - before);

    // Two evenings on nothing but meat, then berries again. By a good fire, for it is winter by then.
    auto meatOnly = [&] { pl.wood = 2000, pl.berries = pl.roots = pl.nuts = pl.parts.fat = pl.parts.bone = 0; pl.dried = 1000; };
    meatOnly();
    until(3, 1);
    CHECK(pl.lean == 1 && !pl.owed);
    until(3, 70);
    CHECK(w.season() == Season::Autumn && w.ripe(Type::Hazel));
    meatOnly();
    until(4, 1);
    CHECK(pl.lean == 2);
    until(4, 60);
    meatOnly();
    pl.parts.bone = 40;                                             // marrow will do as well
    until(4, 80);
    CHECK(pl.lean == 0 && pl.parts.bone < 40);
    CHECK(w.winter() && !w.ripe(Type::BerryBush) && !w.ripe(Type::Reeds));
}

// Snares catch while nobody looks, and one person goes round them all.
static void snaresAreTended() {
    int caught = 0, brought = 0;
    for (uint64_t seed = 1; seed <= 4; ++seed) {
        World w(seed);
        std::vector<Id> crew;
        for (const Entity& e : w.entities()) if (e.type == Type::Gatherer && e.owner == 1) crew.push_back(e.id);
        const Vec2 h = center(w.map().start[1]);
        size_t next = 0;
        for (const Vec2 off : {Vec2{9, 0}, Vec2{0, 9}, Vec2{-9, 0}, Vec2{0, -9}, Vec2{7, 7}})
            for (int k = 0; k < 16; ++k) {
                const Vec2 at = h + off + Vec2{Fixed(k % 4 - 2), Fixed(k / 4 - 2)};
                if (!w.canPlace(1, Type::Snare, World::cornerFor(Type::Snare, at)) || !w.reachable(h + Vec2{0, 3}, at)) continue;
                w.apply({.kind = Command::Build, .player = 1, .units = {crew[next++ % crew.size()]}, .at = at, .type = Type::Snare});
                break;
            }
        for (int i = 0; i < 2 * kDayTicks; ++i) {
            w.tick();
            for (const Event& e : w.events()) { caught += e.kind == Event::Snared; brought += e.kind == Event::Deposit && e.type == Type::Snare ? e.value : 0; }
            w.clearEvents();
        }
    }
    std::printf("  %d hares caught, %d meat brought home\n", caught, brought);
    CHECK(caught >= 12 && brought >= caught * kHare / 2);
}

// A deer is more than meat: its hide and bones come home, become clothes, and what needs knowledge waits for it.
static void nothingIsWasted() {
    World w(3);
    CHECK(w.player(1).parts.hide == 10 && w.player(1).parts.bone == 6 && !w.player(1).parts.fur);
    const Id hunter = first(w, Type::Hunter, 1)->id;
    const Vec2 home = first(w, Type::Hearth, 1)->pos;
    const Entity* deer = nullptr;
    for (const Entity& e : w.entities()) if (e.type == Type::Deer && w.reachable(home + Vec2{0, 3}, e) && (!deer || distance(e.pos, home) < distance(deer->pos, home))) deer = &e;
    Command c = order(1, Command::Target, hunter);
    c.target = deer->id;
    w.apply(c);
    for (int i = 0; i < 6000 && w.player(1).parts.hide < 18; ++i) w.tick();
    std::printf("  after the hunt: %d hides, %d bones\n", w.player(1).parts.hide, w.player(1).parts.bone);
    CHECK(w.player(1).parts.hide >= 18 && w.player(1).parts.bone >= 11);

    Player& pl = const_cast<Player&>(w.player(1));
    pl.food = pl.wood = pl.stone = 500;
    pl.parts = {60, 60, 60, 60};
    const Id who = first(w, Type::Gatherer, 1)->id;
    auto build = [&](Type t) {
        Command b = order(1, Command::Build, who);
        b.type = t;
        for (int r = 4; r < 14; ++r)
            for (int x = -r; x <= r; ++x)
                if (const Vec2 at = home + Vec2{x, r}; w.canPlace(1, t, World::cornerFor(t, at))) { b.at = at; w.clearEvents(); w.apply(b); return; }
    };
    build(Type::BoneHouse);
    CHECK(!first(w, Type::BoneHouse, 1) && w.events().back().value == static_cast<int>(Deny::Know));
    build(Type::HideFrame);
    CHECK(first(w, Type::HideFrame, 1) && w.player(1).parts.bone == 58);
    for (int i = 0; i < 3000 && !first(w, Type::HideFrame, 1)->built(); ++i) w.tick();
    const Entity& frame = *first(w, Type::HideFrame, 1);
    CHECK(frame.built());
    CHECK(w.canQueue(1, frame, Type::None, Tech::FurCoats) == Deny::Know);
    const_cast<Player&>(w.player(1)).tech[static_cast<size_t>(Tech::Furs)] = true;
    CHECK(w.canQueue(1, frame, Type::None, Tech::FurCoats) == Deny::None);
}

// A child alone with a fever goes down; one with a grown-up at its side gets well.
static void feverNeedsCare() {
    for (const bool cared : {false, true}) {
        World w(3);
        const Entity* hearth = first(w, Type::Hearth, 1);
        const Id kid = first(w, Type::Gatherer, 1)->id;
        std::vector<Id> grown;
        for (const Entity& e : w.entities()) if (e.owner == 1 && e.type == Type::Gatherer && e.id != kid) grown.push_back(e.id);
        for (const Entity& e : w.entities()) if (e.owner == 1 && e.type == Type::Hunter) const_cast<Entity&>(e).sick = 5 * kSickTicks;  // no idle hands
        Entity& k = *const_cast<Entity*>(w.find(kid));
        k.pos = k.prev = hearth->pos + Vec2{0, 3};
        k.grownAt = w.now() + 6000;
        k.sick = kSickTicks;
        k.hp = def(k.type).hp / 2;
        const Entity* tree = first(w, Type::Tree, 0, [&](const Entity& e) { return distance(e.pos, w.find(kid)->pos) > 8 && w.reachable(w.find(kid)->pos, e); });
        Command c = order(1, Command::Target, grown[0]);
        c.units = grown;
        c.target = tree->id;                                        // everybody is busy
        w.apply(c);
        if (cared) { Command sit = order(1, Command::Target, grown[0]); sit.target = kid; w.apply(sit); }
        bool fell = false;
        for (int i = 0; i < 2300 && w.find(kid) && w.find(kid)->sick && !fell; ++i) { w.tick(); fell = !w.find(kid) || w.find(kid)->downed(); }
        std::printf("  %s: %s, hp %d, sick %d, tick %u\n", cared ? "watched over" : "alone", fell ? "went down" : "got well", w.find(kid) ? w.find(kid)->hp : 0, w.find(kid) ? w.find(kid)->sick : 0, w.now());
        CHECK(fell == !cared);
    }
}

// Two at work side by side are no wall for their own people.
static void nobodyLeansForEver() {
    int leaning = 0;
    for (uint64_t seed = 1; seed <= 4; ++seed) {
        World w(seed);
        Bot one(1, false), two(2, false);
        std::map<uint32_t, int> was;
        while (w.day() <= 2) {
            one.think(w), two.think(w), w.tick(), w.clearEvents();
            for (const Entity& e : w.entities()) {
                if (e.type == Type::None || !isHuman(e.type)) continue;
                int& before = was[e.id.v];
                leaning += (e.task == Task::Gather || e.task == Task::Return) && before < 40 && e.stuck >= 40;
                before = e.stuck;
            }
        }
    }
    std::printf("  %d times somebody stood still for two seconds on the way to work or home\n", leaning);
    CHECK(leaning < 30);                                            // it was 61 when whoever works pushed everybody back
}

// A fire is moved without anybody sitting in the dark, and without paying twice.
static void firesAreMoved() {
    for (uint64_t seed = 1; seed <= 4; ++seed) {
        World w(seed);
        const Entity* who = first(w, Type::Gatherer, 1);
        const Vec2 home = first(w, Type::Hearth, 1)->pos;
        const Id id = who->id;
        const auto spot = [&](int from) {
            for (int r = from; r < 14; ++r)
                for (int k = -r; k <= r; ++k)
                    for (const Vec2 d : {Vec2{Fixed(r), Fixed(k)}, Vec2{Fixed(-r), Fixed(k)}}) if (w.canPlace(1, Type::Campfire, World::cornerFor(Type::Campfire, home + d))) return home + d;
            return home;
        };
        const auto fires = [&](bool built) { return std::count_if(w.entities().begin(), w.entities().end(), [&](const Entity& e) { return e.type == Type::Campfire && e.owner == 1 && e.built() == built; }); };
        Command c = order(1, Command::Build, id);
        c.type = Type::Campfire;
        c.at = c.to = spot(4);
        w.apply(c);
        for (int i = 0; i < 60 * kTicksPerSecond && !fires(true); ++i) w.tick();
        CHECK(fires(true) == 1);
        const Id old = first(w, Type::Campfire, 1)->id;
        Command move{.kind = Command::Shift, .player = 2, .target = old, .at = spot(7)};
        w.apply(move);
        CHECK(fires(false) == 0);                                   // it is not theirs
        move.player = 1;
        const int wood = w.player(1).wood;
        w.apply(move);
        CHECK(fires(false) == 1 && w.player(1).wood == wood);
        move.at = spot(9);
        w.apply(move);                                              // thought better of it: the first place is given up
        CHECK(fires(false) == 1 && w.player(1).wood == wood);
        if (seed == 2) w = *World::load(w.save());                  // a game that is saved in between goes on with it
        for (int i = 0; i < 120 * kTicksPerSecond && w.find(old); ++i) { w.tick(); CHECK(fires(true) >= 1); }
        const Entity* now = first(w, Type::Campfire, 1);
        CHECK(!w.find(old) && fires(true) == 1 && fires(false) == 0);
        CHECK(now && distance(now->pos, move.at) < 1 && now->fuel > 0 && !now->target);
    }
}

// What was built comes down again, by hand: hides, bones and flint as good as they were, two thirds of the wood, and what a fire has not burnt.
static void whatWasBuiltComesDown() {
    for (uint64_t seed = 1; seed <= 3; ++seed) {
        World w(seed);
        Player& pl = const_cast<Player&>(w.player(1));
        const Id id = first(w, Type::Gatherer, 1)->id;
        const Vec2 home = first(w, Type::Hearth, 1)->pos;
        const auto spot = [&](Type t, int from) {
            for (int r = from; r < 16; ++r)
                for (int k = -r; k <= r; ++k)
                    for (const Vec2 d : {Vec2{Fixed(r), Fixed(k)}, Vec2{Fixed(-r), Fixed(k)}, Vec2{Fixed(k), Fixed(r)}}) if (w.canPlace(1, t, World::cornerFor(t, home + d)) && w.reachable(w.find(id)->pos, home + d)) return home + d;
            return home;
        };
        const auto build = [&](Type t, bool wait) {
            pl.wood = 500, pl.stone = 200, pl.parts = {20, 20, 60, 0, 0};       // nobody gathers here for its own sake
            Command c = order(1, Command::Build, id);
            c.type = t, c.at = c.to = spot(t, 4);
            w.apply(c);
            const Id site = w.find(id)->target;
            for (int i = 0; wait && i < 200 * kTicksPerSecond && w.find(site) && !w.find(site)->built(); ++i) w.tick();
            CHECK(w.find(site) && w.find(site)->type == t && w.find(site)->built() == wait);
            return site;
        };
        const auto down = [&](Id what, int player = 1) { w.clearEvents(), w.apply({.kind = Command::TakeDown, .player = static_cast<uint8_t>(player), .target = what}); };
        const auto wait = [&](Id what) { int n = 0; for (; n < 200 * kTicksPerSecond && w.find(what); ++n) w.tick(); CHECK(!w.find(what)); return n; };
        const auto calm = [&] { for (const Entity& e : w.entities()) if (e.owner == 1 && isHuman(e.type)) w.apply({.kind = Command::Stop, .player = 1, .units = {e.id}}); };
        calm();

        const Id hearth = first(w, Type::Hearth, 1)->id;
        down(hearth);
        CHECK(!w.find(hearth)->undone && w.events().size() == 1 && w.events()[0].kind == Event::Denied);        // the only one
        const_cast<Entity*>(w.find(hearth))->queue = {{Type::Gatherer, Tech::Count, 0}};
        CHECK(w.canTakeDown(*w.find(hearth)) == Deny::Last);        // and that is the reason, whatever is going on there
        const_cast<Entity*>(w.find(hearth))->queue.clear();

        const Id hut = build(Type::Hut, true);
        const Cost cost = w.costOf(1, Type::Hut);
        down(hut, 2);
        CHECK(!w.find(hut)->undone);                                // it is not theirs
        w.apply({.kind = Command::Rest, .player = 1, .units = {first(w, Type::Hunter, 1) ? first(w, Type::Hunter, 1)->id : id}});
        Player was = pl;
        down(hut);
        CHECK(w.find(hut)->undone && pl.wood == was.wood);          // nothing comes back before it is done
        if (seed == 2) w = *World::load(w.save());
        const int took = wait(hut);
        const Player& now = w.player(1);
        CHECK(took > def(Type::Hut).makeTicks / 3 - 2 && took < def(Type::Hut).makeTicks * 2);
        CHECK(now.wood - was.wood <= cost.wood * 2 / 3 + 1 && now.wood - was.wood > cost.wood / 2 && now.parts.hide - was.parts.hide == cost.parts.hide);
        for (const Entity& e : w.entities()) CHECK(e.type == Type::None || e.within != hut);
        if (seed == 2) continue;                                    // `pl` belonged to the world before

        const Id rack = build(Type::DryingRack, true);              // thought better of it
        down(rack);
        for (int i = 0; i < 100 * kTicksPerSecond && w.find(rack)->progress > def(Type::DryingRack).makeTicks / 2; ++i) w.tick();
        const int wood = pl.wood, left = w.find(rack)->progress;
        CHECK(!w.find(rack)->built() && w.salvage(*w.find(rack)).wood == w.costOf(1, Type::DryingRack).wood * 2 / 3);
        down(rack);
        CHECK(w.find(rack) && !w.find(rack)->undone && pl.wood == wood);
        for (int i = 0; i < 100 * kTicksPerSecond && !w.find(rack)->built(); ++i) w.tick();
        CHECK(w.find(rack)->built() && left > 0);                   // whoever was at it puts it right again
        down(rack);                                                 // to stop just before the end and begin anew brings no more than to go through with it
        for (int i = 0; i < 100 * kTicksPerSecond && w.find(rack)->progress > 20; ++i) w.tick();
        down(rack);
        CHECK(!w.find(rack)->undone && w.salvage(*w.find(rack)).wood == w.costOf(1, Type::DryingRack).wood * 2 / 3);

        const Id fire = build(Type::Campfire, true);
        for (int i = 0; i < 10 * kTicksPerSecond; ++i) w.tick();
        const int laid = w.find(fire)->fuel, before = pl.wood;
        CHECK(laid > 10 && w.salvage(*w.find(fire)).wood >= laid + 13);
        down(fire);
        CHECK(wait(fire) < 60 * kTicksPerSecond && pl.wood >= before + laid && pl.wood <= before + laid + 20);

        const Id near = build(Type::Campfire, true);                // one that was to burn elsewhere is paid back once, and burns nowhere
        w.apply({.kind = Command::Shift, .player = 1, .target = near, .at = spot(Type::Campfire, 9)});
        CHECK(std::count_if(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.type == Type::Campfire && e.owner == 1; }) == 2);
        down(near);
        wait(near);
        CHECK(!first(w, Type::Campfire, 1));

        calm();
        const Id other = build(Type::Hearth, true);                 // of two hearths one can go. If the other is lost meanwhile, this one can still be kept
        down(hearth);
        CHECK(w.find(hearth)->undone);
        const_cast<Entity*>(w.find(other))->undone = true;
        CHECK(w.canTakeDown(*w.find(hearth)) == Deny::Last);
        down(hearth);
        CHECK(!w.find(hearth)->undone);
        const_cast<Entity*>(w.find(other))->undone = false;
        calm();

        const Id plan = build(Type::Lodge, false);
        const int all = w.salvage(*w.find(plan)).wood;
        CHECK(w.find(plan)->progress <= 0 && all == w.costOf(1, Type::Lodge).wood);
        const int had = pl.wood;
        down(plan);
        CHECK(!w.find(plan) && pl.wood == had + all);               // nobody had begun: all of it, at once

        Command c = order(1, Command::Build, id);                   // a fence comes down in one go
        c.type = Type::Fence, c.at = spot(Type::Fence, 7), c.to = c.at + Vec2{4, 0};
        w.apply(c);
        const auto stakes = [&](bool built) { return std::count_if(w.entities().begin(), w.entities().end(), [&](const Entity& e) { return e.type == Type::Fence && e.owner == 1 && e.built() == built; }); };
        for (int i = 0; i < 200 * kTicksPerSecond && stakes(false); ++i) w.tick();
        CHECK(stakes(true) >= 3 && !stakes(false));
        const auto many = stakes(true);
        w.apply({.kind = Command::TakeDown, .player = 1, .target = first(w, Type::Fence, 1)->id, .type = Type::Fence});
        CHECK(std::count_if(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.type == Type::Fence && e.undone; }) == many);
        for (int i = 0; i < 200 * kTicksPerSecond && stakes(true) + stakes(false); ++i) w.tick();
        CHECK(!stakes(true) && !stakes(false));
    }
}

// Houses set close together leave a yard. The one that would close it is refused, and with a gap it is not.
static void nobodyIsShutIn() {
    int tried = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        World w(seed);
        Player& pl = const_cast<Player&>(w.player(1));
        const Id id = first(w, Type::Gatherer, 1)->id;
        const Vec2 home = first(w, Type::Hearth, 1)->pos;
        pl.wood = pl.stone = 5000;
        pl.parts.hide = 500;
        std::optional<Tile> yard;                                   // a tile with room for four huts round it
        for (int y = -12; y <= 12 && !yard; ++y)
            for (int x = -12; x <= 12 && !yard; ++x) {
                const Tile t = tileOf(home + Vec2{Fixed(x), Fixed(y)});
                bool all = true;
                for (int j = -3; j <= 3 && all; ++j) for (int i = -3; i <= 3 && all; ++i) all = Map::inside({t.x + i, t.y + j}) && w.canPlace(1, Type::Campfire, {t.x + i, t.y + j});
                if (all) yard = t;
            }
        if (!yard) continue;
        ++tried;
        const_cast<Entity*>(w.find(id))->pos = center(*yard);
        const Tile round[] = {{yard->x - 1, yard->y - 2}, {yard->x + 1, yard->y - 1}, {yard->x, yard->y + 1}, {yard->x - 2, yard->y}};        // each closes one side and a corner
        for (int i = 0; i < 4; ++i) {
            CHECK(w.shutsIn(1, Type::Hut, round[i]) == (i == 3));
            CHECK(!w.shutsIn(2, Type::Hut, round[i]));              // of the others nobody is in there
            Command c = order(1, Command::Build, id);
            c.type = Type::Hut;
            c.at = c.to = {Fixed(round[i].x + 1), Fixed(round[i].y + 1)};
            const auto before = std::count_if(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.type == Type::Hut && e.owner == 1; });
            w.clearEvents();
            w.apply(c);
            const auto after = std::count_if(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.type == Type::Hut && e.owner == 1; });
            CHECK(after - before == (i < 3));
            if (i == 3) CHECK(std::any_of(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == Event::Denied && e.value == static_cast<int>(Deny::Shut); }));
            const_cast<Entity*>(w.find(id))->pos = center(*yard);
        }
    }
    CHECK(tried > 0);
}

static void winterNightsAreSleptThrough() {
    World w(2, Land::Valley, true);                                 // nobody gives orders in this winter, and a hard one would leave them without fire
    Bot bot(1);
    auto until = [&](int day, int percent) { while (w.day() < day || w.dayTick() < kDayTicks * percent / 100) { if (!w.winter()) bot.think(w); w.tick(); w.clearEvents(); } };
    until(2, 90);
    CHECK(!w.asleep(1));                                            // in summer the night is for whoever wants it
    until(4, 73);
    int eating = 0, graveside = 0;                                  // a funeral comes before the meal
    for (const Entity& e : w.entities())
        if (e.owner == 1 && isHuman(e.type)) { eating += e.task == Task::Supper; graveside += e.task == Task::Bury || e.task == Task::Mourn; }
    const int before = w.player(1).eats() + w.player(1).raw, meal = w.mealFor(1);
    until(4, 75);
    const int cost = before - w.player(1).eats() - w.player(1).raw;
    std::printf("  %d at the fire, %d at a grave, the meal took %d of %d\n", eating, graveside, cost, meal);
    CHECK(eating > 0 && eating + graveside > 6 && cost > meal / 2 && cost <= meal);
    until(4, 90);
    CHECK(w.winter() && w.night() && w.asleep(1));
    const Entity* guard = nullptr;
    int people = 0, inside = 0, round = 0;                          // in a hut, or in a place of their own by the fire, where everybody sees them
    const Entity* hearth = first(w, Type::Hearth, 1);
    std::vector<Vec2> beds;
    for (const Entity& e : w.entities())
        if (isHuman(e.type) && e.owner == 1) {
            ++people;
            if (const Entity* roof = w.find(e.within)) { ++inside; CHECK(isRoof(roof->type)); }
            else if (e.task == Task::Rest) {
                round += distance(e.pos, hearth->pos) < 4.3_fx && distance(e.pos, hearth->pos) > 2;
                for (const Vec2 o : beds) CHECK(distance(o, e.pos) > 0.6_fx);
                beds.push_back(e.pos);
            }
            if (!w.child(e)) guard = &e;
        }
    std::printf("  %d of %d in huts, %d round the fire\n", inside, people, round);
    CHECK(people > 6 && round > 0 && inside + round == people);
    w.apply(order(1, Command::Stop, guard->id));
    for (int i = 0; i < 1500; ++i) w.tick();
    CHECK(w.night() && !w.asleep(1) && !guard->within && guard->task != Task::Rest);
    until(5, 30);
    for (const Entity& e : w.entities()) if (isHuman(e.type) && e.owner == 1 && !e.sick) CHECK(!e.within);   // up with the sun
}

// Whoever is sent somewhere looks where they go. They used to go backwards, for seconds, whenever the way led right behind them, or somebody was in it.
static void nobodyWalksBackwards() {
    int steps = 0, back = 0, longest = 0;
    for (const uint64_t seed : {1, 2}) {
        World w(seed);
        Bot one(1), two(2);
        std::map<uint32_t, int> spell;
        for (int i = 0; i < 6000; ++i) {
            one.think(w), two.think(w), w.tick(), w.clearEvents();
            for (const Entity& e : w.entities()) {
                if (!isHuman(e.type) || e.within || e.bearer || e.airborne || e.step >= e.path.size()) continue;
                const Vec2 went = e.pos - e.prev;
                const Fixed far = length(went);
                if (far * 20 < 0.1_fx) continue;
                const bool wrong = dot(went, e.facing) < far * -0.5_fx;
                ++steps, back += wrong;
                spell[e.id.v] = wrong ? spell[e.id.v] + 1 : 0;
                longest = std::max(longest, spell[e.id.v]);
            }
        }
    }
    std::printf("  %d steps, %.2f %% of them backwards, %d ticks on end at most\n", steps, 100.0 * back / steps, longest);
    CHECK(steps > 20000 && back * 100 < steps && longest <= 30);
}

// The cold. A house without a fire helps a little, and nobody mends in it as they do beside one. Whom it has felled nobody can help where they lie: they are
// carried to a fire, and without one they die.
static void onlyAFireHelps() {
    World w(3);
    Player& pl = const_cast<Player&>(w.player(1));
    Bot bot(1);
    while (w.day() < 4 || w.dayTick() < kDayTicks * 40 / 100) { bot.think(w); w.tick(); w.clearEvents(); pl.wood = std::max(pl.wood, 300); }
    std::vector<Entity*> grown;
    Entity *hearth = const_cast<Entity*>(first(w, Type::Hearth, 1)), *hut = nullptr;
    for (const Entity& e : w.entities()) {
        if (e.owner == 1 && isHuman(e.type) && !w.child(e) && !e.sick && !e.downed()) grown.push_back(const_cast<Entity*>(&e));
        if (e.owner == 1 && e.type == Type::Hut && e.built()) hut = const_cast<Entity*>(&e);
        if (e.type == Type::Wolf || e.type == Type::Bear || e.type == Type::Lion) const_cast<Entity&>(e).pos = const_cast<Entity&>(e).home = {4, 4};
    }
    CHECK(grown.size() > 4 && hut);
    if (grown.size() < 5 || !hut) return;
    const Id a = grown[0]->id, b = grown[1]->id;

    // One lies in the snow a good way off, and somebody who stands by them picks them up.
    Vec2 out = hearth->pos;
    for (int r = 9; r < 14 && out == hearth->pos; ++r) for (int k = 0; k < 16 && out == hearth->pos; ++k) {
        const Vec2 p = hearth->pos + Vec2{sin(kPi * k / 8 - kPi), cos(kPi * k / 8 - kPi)} * r;
        if (Map::inside(tileOf(p)) && w.walkable(tileOf(p)) && !w.map().water(tileOf(p)) && w.reachable(p, *hearth, peopleOf(1))) out = p;
    }
    const auto fell = [&](Id id, Vec2 at) {
        Entity& e = *const_cast<Entity*>(w.find(id));
        w.apply(order(1, Command::Stop, id));
        e.pos = e.prev = at, e.task = Task::Down, e.downedAt = w.now(), e.harm = Cause::Cold, e.falls = 1, e.hp = 0, e.warmth = 0, e.tended = 0;
    };
    for (Entity* e : grown) if (e->id != a && e->id != b) w.apply(order(1, Command::Rest, e->id));
    fell(a, out);
    w.apply(order(1, Command::Stop, b));
    Entity& helper = *const_cast<Entity*>(w.find(b));
    helper.pos = helper.prev = out + Vec2{0.8_fx, 0}, helper.warmth = kWarm;
    Command save = order(1, Command::Target, b);
    save.target = a;
    w.apply(save);
    int carried = 0, atFire = 0;
    bool up = false;
    for (int i = 0; i < 900 && !up && w.find(a) && isHuman(w.find(a)->type); ++i) {
        pl.wood = 300;
        w.tick(), w.clearEvents();
        const Entity& e = *w.find(a);
        up = !e.downed();
        carried += e.bearer == b && distance(e.pos, w.find(b)->pos) < 0.1_fx;
        atFire += e.downed() && !e.bearer && distance(e.pos, hearth->pos) < 5;
        if (!up && !e.bearer && distance(e.pos, hearth->pos) > 6) CHECK(!e.tended);         // hands alone do nothing
        if (i == 60) { const std::optional<World> copy = World::load(w.save()); CHECK(copy && copy->checksum() == w.checksum()); }
    }
    std::printf("  carried for %d ticks, %d beside the fire, %s\n", carried, atFire, up ? "saved" : "dead");
    CHECK(up && carried > 40 && atFire >= kTendTicks / 2);

    // Without a fire nobody can be sent to help, and it is over in half a minute.
    for (const Entity& e : w.entities()) if (e.type == Type::Hearth || e.type == Type::Campfire) const_cast<Entity&>(e).fuel = 0;
    pl.wood = pl.parts.bone = pl.parts.fat = 0;
    fell(a, out);
    w.clearEvents();
    w.apply(save);
    CHECK(std::any_of(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == Event::Denied && e.value == static_cast<int>(Deny::NoFire); }) && w.find(b)->task != Task::Tend);
    int lasted = 0;
    for (; lasted < 900 && w.find(a) && isHuman(w.find(a)->type); ++lasted) pl.wood = pl.parts.bone = pl.parts.fat = 0, w.tick(), w.clearEvents();
    CHECK(lasted <= kFrozenTicks + 2);

    // In a hut without a fire it gets cold only a little slower than outside, and hardly anybody mends.
    int left[2] = {}, mended[2] = {};
    pl.tech[static_cast<size_t>(Tech::Furs)] = pl.tech[static_cast<size_t>(Tech::FurCoats)] = false;         // in what everybody wears: furs halve it
    for (const bool warm : {false, true}) {
        hearth->fuel = warm ? 60 : 0;
        Entity& e = *const_cast<Entity*>(w.find(b));
        w.apply(order(1, Command::Stop, b));
        e.pos = e.prev = hut->pos + Vec2{0, 1.6_fx}, e.warmth = kWarm, e.hp = 10, e.sick = 0, e.downedAt = 0;
        Command in = order(1, Command::Rest, b);
        w.apply(in);
        in.kind = Command::Target, in.target = hut->id;
        w.apply(in);
        for (int i = 0; i < 300; ++i) {
            for (const Entity& o : w.entities())                    // nobody else needs help, or they would get up and give it
                if (o.owner == 1 && isHuman(o.type) && o.id != b) { Entity& well = const_cast<Entity&>(o); well.hp = def(o.type).hp, well.sick = 0, well.warmth = kWarm; if (o.downed()) well.task = Task::Idle, well.downedAt = 0; }
            pl.wood = warm ? 300 : 0, pl.parts.bone = pl.parts.fat = 0, w.tick(), w.clearEvents();
        }
        CHECK(w.find(b)->within == hut->id);
        left[warm] = w.find(b)->warmth, mended[warm] = w.find(b)->hp - 10;
    }
    std::printf("  a quarter of a minute in a hut: cold it leaves %d of 1000 warmth and mends %d, warm %d and %d\n", left[0], mended[0], left[1], mended[1]);
    CHECK(left[1] > 950 && left[0] < left[1] - 40 && mended[1] >= mended[0] * 3 && mended[1] > 20);
}

// What the owner asked for after the first evening. Five people who do nothing but cut wood can put some by in winter if they have an axe and baskets, and hold out
// without; and a tribe without a stick of wood does not live through two winter nights, not even in fur coats.
static void woodIsLife() {
    int brought[2] = {}, eaten[2] = {}, lived = 0, tribes = 0;
    for (const uint64_t seed : {1, 2, 3, 4, 5, 6}) {
        World start(seed);
        Bot a(1, false), b(2, false);
        while (start.day() < 4) { a.think(start); b.think(start); start.tick(); start.clearEvents(); }
        for (const bool tools : {false, true}) {
            World w = *World::load(start.save());
            Player& pl = const_cast<Player&>(w.player(1));
            pl.wood = 3000, pl.dried += 1000, pl.food += 1000;
            pl.tech[static_cast<size_t>(Tech::HaftedAxe)] = pl.tech[static_cast<size_t>(Tech::Baskets)] = tools;
            const Vec2 home = first(w, Type::Hearth, 1)->pos;
            std::vector<Id> five;
            for (const Entity& e : w.entities()) if (e.owner == 1 && e.type == Type::Gatherer && !w.child(e) && !e.sick && !e.downed() && five.size() < 5) five.push_back(e.id);
            CHECK(five.size() == 5);
            eaten[tools] += w.burns(1);
            while (w.day() < 5) {
                const bool light = w.dayTick() > kDayTicks / 5 && w.dayTick() < kDayTicks * 7 / 10;
                if (light && w.now() % 200 == 0)
                    for (const Id id : five)
                        if (const Entity* e = w.find(id); e && !e->downed() && (e->task == Task::Idle || e->lastWork != Type::Tree)) {
                            Command c = order(1, Command::Target, id);
                            const Entity* tree = nullptr;
                            for (const Entity& t : w.entities()) if (t.type == Type::Tree && t.amount > 0 && !t.falling() && (!tree || distance(t.pos, home) < distance(tree->pos, home)) && w.reachable(e->pos, t)) tree = &t;
                            if (tree) c.target = tree->id, w.apply(c);
                        }
                w.tick();
                for (const Event& e : w.events()) if (e.kind == Event::Deposit && e.player == 1 && e.type == Type::Tree) brought[tools] += e.value;
                w.clearEvents();
            }
        }
        Player& pl = const_cast<Player&>(start.player(1));
        pl.tech[static_cast<size_t>(Tech::Furs)] = pl.tech[static_cast<size_t>(Tech::FurCoats)] = true;
        for (const Entity& e : start.entities()) if (e.owner == 1 && (e.type == Type::Hearth || e.type == Type::Campfire)) const_cast<Entity&>(e).fuel = 0;
        while (pl.alive && start.day() < 6) { pl.wood = pl.parts.bone = pl.parts.fat = 0, pl.dried = 500; start.tick(); start.clearEvents(); }
        ++tribes, lived += pl.alive;
    }
    std::printf("  five woodcutters in a winter day: %d of %d with bare hands, %d of %d with axe and baskets; without wood %d of %d tribes lived\n", brought[0], eaten[0], brought[1], eaten[1], lived, tribes);
    CHECK(brought[0] * 10 > eaten[0] * 7 && brought[1] * 10 > eaten[1] * 11 && brought[1] > brought[0]);
    CHECK(!lived);
}

// Winter eats wood. Whoever has enough of it sits by a fire that never goes out, whoever gives a few orders and looks away does not live to see
// the spring, and in a gentle winter the same people do.
static void winterEatsWood() {
    int eaten[2] = {}, fallen[2] = {}, dark = 0;
    for (const bool gentle : {false, true}) {
        World w(3, Land::Valley, gentle);
        Player& pl = const_cast<Player&>(w.player(1));
        pl.wood = 9000;
        const Entity* hearth = first(w, Type::Hearth, 1);
        while (w.day() < 4) w.tick();
        const int before = pl.wood, wants = w.burns(1);
        bool lit = true;
        while (w.day() < 5) { w.tick(); lit &= hearth->lit(); }
        eaten[gentle] = before - pl.wood;
        CHECK(lit && !pl.dark && std::abs(eaten[gentle] - wants) < wants / 10);
        CHECK(World::load(w.save())->gentle() == gentle && World::load(w.save())->checksum() == w.checksum());
        for (uint64_t seed = 1; seed <= 4; ++seed) {
            World v(seed, Land::Valley, gentle);
            std::vector<Id> people;
            for (const Entity& e : v.entities()) if (e.owner == 1 && isHuman(e.type)) people.push_back(e.id);
            for (size_t i = 0; i < people.size(); ++i) {
                Command c = order(1, Command::Target, people[i]);
                const Entity& who = *v.find(people[i]);
                c.target = closest(v, who.type == Type::Hunter ? Type::Deer : i ? Type::BerryBush : Type::Tree, who.pos)->id;     // a single woodcutter
                v.apply(c);
            }
            while (v.player(1).alive && v.day() < 7) { v.tick(); v.clearEvents(); }
            fallen[gentle] += !v.player(1).alive;
            dark += !gentle && v.player(1).dark;
            if (!v.player(1).alive && !gentle) CHECK(!whatEndedThem(v.player(1)).empty());
        }
    }
    std::printf("  a winter day eats %d wood, a gentle one %d; left alone with one woodcutter %d and %d of 4 tribes died, %d had no wood left\n", eaten[0], eaten[1], fallen[0], fallen[1], dark);
    CHECK(std::abs(eaten[0] - eaten[1] * kHardWinter / 100) < eaten[0] / 10);
    CHECK(fallen[0] >= 3 && fallen[1] <= 1 && dark >= fallen[0]);
}

// Two tribes that raid each other: far more people run than fall, and whoever has lost heart will not be sent back in.
static void bandsBreakAndRun() {
    int broke = 0, fell = 0, asked = 0, denied = 0;
    for (const uint64_t seed : {1, 2, 3, 4}) {                      // matches in which both sides go raiding, and gentle winters leave them time for it
        World w(seed, Land::Valley, true);
        Bot one(1), two(2);
        one.mingles = two.mingles = false;                          // whoever sits at one fire and marries does not raid
        while (w.day() < 11) {
            one.think(w);
            two.think(w);
            w.tick();
            const std::vector<Event> news = w.events();
            w.clearEvents();
            for (const Entity& e : w.entities()) if (e.type != Type::None && (e.darts < 0 || e.darts > 4)) { CHECK(!"a bundle of spears"); return; }
            for (const Event& e : news) {
                fell += e.kind == Event::Downed && e.cause == Cause::Spear;
                if (e.kind != Event::Broke || e.value) continue;
                ++broke;
                const Entity* p = w.find(e.target);
                const Entity* foe = w.find(e.who);
                if (!p || !foe || p->downed() || !p->scared(w.now()) || asked >= 5) continue;
                ++asked;
                Command back = order(p->owner, Command::Target, p->id);
                back.target = foe->id;
                w.apply(back);
                CHECK(p->task != Task::Attack);
                for (const Event& d : w.events()) denied += d.kind == Event::Denied && d.value == static_cast<int>(Deny::Afraid);
                Command away = order(p->owner, Command::Move, p->id);   // to get away is all they hear
                away.at = center(w.map().start[p->owner]) + Vec2{0, 3};
                w.apply(away);
                CHECK(p->task == Task::Move);
                w.clearEvents();
            }
        }
    }
    std::printf("  %d lost heart, %d fell, %d of %d orders refused\n", broke, fell, denied, asked);
    CHECK(broke > fell && fell > 0 && asked > 0 && denied == asked);
}

// What happens is told by the fire and painted on the rock. Without a wall only so much is remembered.
static void deedsAreTold() {
    int tales = 0, painted = 0, braver = 0, called = 0;
    for (const uint64_t seed : {2, 11}) {
        World w(seed);
        Bot one(1), two(2);
        while (w.day() < 10) {
            one.think(w);
            two.think(w);
            if (w.day() == 2 && w.dayTick() == kDayTicks / 2) w.apply({.kind = Command::Call, .player = 1, .units = {first(w, Type::Hearth, 1)->id}});   // a summer evening
            w.tick();
            const std::vector<Event> news = w.events();
            w.clearEvents();
            for (const Event& e : news) {
                if (e.kind == Event::Painted) ++painted;
                if (e.kind != Event::Tale) continue;
                ++tales;
                called += w.day() == 2;
                const Player& pl = w.player(e.player);
                CHECK(e.value >= 0 && e.value < static_cast<int>(pl.deeds.size()) && pl.teller == e.who && !told(pl.deeds[static_cast<size_t>(e.value)]).empty());
                CHECK(!pl.owed);                                    // nobody tells stories to the hungry
            }
            if (w.day() == 5 && w.dayTick() == 0) for (const Entity& e : w.entities()) braver += e.type != Type::None && isHuman(e.type) && e.heart > w.now();
        }
        for (int p = 1; p < kPlayers; ++p) {
            const std::vector<Deed>& all = w.player(p).deeds;
            CHECK(!all.empty() && std::count_if(all.begin(), all.end(), [](const Deed& d) { return !d.painted; }) <= 14);
        }
        const std::optional<World> again = World::load(w.save());
        CHECK(again && again->player(1).deeds.size() == w.player(1).deeds.size());
    }
    std::printf("  %d tales, %d of them on a called summer evening, %d people the braver for it, %d paintings\n", tales, called, braver, painted);
    CHECK(tales > 12 && called > 0 && braver > 10 && painted > 0);
}

// Dawn and dusk of every country are what its latitude makes them, and the dark counts for fires and beasts, not for bedtime.
static void sunFollowsLatitude() {
    const double pi = std::acos(-1.0);
    for (const Country& c : kNorth)
        for (const auto& [noon, sun] : {std::pair{4.5, c.winter}, std::pair{0.5, c.between}, std::pair{2.5, c.summer}, std::pair{3.5, c.between}}) {      // noon of a day of the year
            const double tilt = -23.4 * std::cos(2 * pi * (noon - 5) / 6) * pi / 180, half = std::acos(std::clamp(-std::tan(c.latitude * pi / 180) * std::tan(tilt), -1.0, 1.0)) / pi * 500;
            CHECK(std::abs(sun.dusk - sun.dawn - half * 2) < 4);
            CHECK(sun.dawn == sun.dusk || sun.dawn + sun.dusk == 1000);
        }
    int dark[kFarthest + 1][6] = {}, noon[kFarthest + 1] = {}, burns[kFarthest + 1] = {};
    for (int n = 0; n <= kFarthest; ++n) {
        World w(1, Land::Valley, false, n);
        CHECK(w.north() == n);
        burns[n] = w.burns(1);
        while (w.day() < 7 || w.dayTick() < kDayTicks * 29 / 100) {
            dark[n][w.day() % 6] += w.dark();
            if (w.day() == 5 && w.dayTick() == kDayTicks / 2) noon[n] = w.temperature();
            w.tick();
            w.clearEvents();
        }
        CHECK(w.night() == false);
        if (n) CHECK(dark[n][4] >= dark[n - 1][4] && dark[n][2] <= dark[n - 1][2] && noon[n] < noon[n - 1] && burns[n] >= burns[n - 1]);
        std::printf("  %-20s %d N: dark %2d%% of a winter day, %2d%% of a summer day; %3d degrees at noon in winter; a hearth burns %d\n", kNorth[n].name, kNorth[n].latitude,
                    dark[n][4] * 100 / kDayTicks, dark[n][2] * 100 / kDayTicks, noon[n], burns[n]);
    }
    CHECK(dark[kFarthest][4] == kDayTicks && dark[kFarthest][5] == kDayTicks && !dark[kFarthest][2] && burns[0] > 250 && burns[0] < 290);
}

// Every land further north has fewer trees and more to hunt, nobody else lives beyond the last trees, and the last one has a coast.
static void theNorthIsBare() {
    for (const uint64_t seed : {1, 2, 3, 4, 5}) {
        int trees[kFarthest + 1] = {}, herds[kFarthest + 1] = {};
        for (int n = 0; n <= kFarthest; ++n) {
            World w(seed, Land::Valley, false, n);
            int people = 0, others = 0, seals = 0, mammoths = 0;
            for (const Entity& e : w.entities()) {
                trees[n] += e.type == Type::Tree && !e.drifted();
                herds[n] += e.type == Type::Deer;
                mammoths += e.type == Type::Mammoth;
                seals += e.type == Type::Seal;
                people += e.owner == 1 && isHuman(e.type);
                others += e.owner == 2;
            }
            CHECK(people == 6 && w.player(1).alive && mammoths > 0);
            CHECK((others > 0) == (n < kOpen) && w.player(2).alive == (n < kOpen));
            CHECK((w.map().holes.size() >= 5) == (n == kFarthest) && (seals > 0) == (n == kFarthest));
            CHECK(w.canGo(1) == (n == kFarthest ? Deny::Busy : Deny::TooSoon));
            Command go = order(1, Command::North, w.campOf(1)->id);
            w.apply(go);
            w.tick();
            CHECK(w.north() == n);                          // nobody leaves a land whose winter they do not know
            const std::optional<World> copy = World::load(w.save());
            CHECK(copy && copy->checksum() == w.checksum() && copy->north() == n);
            for (const Event& e : w.events()) CHECK(e.kind != Event::PlayerFallen);
        }
        for (int n = 1; n <= kFarthest; ++n) CHECK(trees[n] < trees[n - 1]);
        CHECK(trees[kFarthest] == 0 && herds[kFarthest - 1] > herds[0]);
        std::printf("  seed %d: trees %d %d %d %d %d, deer %d %d %d %d %d\n", static_cast<int>(seed), trees[0], trees[1], trees[2], trees[3], trees[4], herds[0], herds[1], herds[2], herds[3], herds[4]);
    }
}

// A tribe goes on to the next land: the same people with all they are and know, no more than they can carry, and one evening's meal the poorer.
static void theTribeGoesNorth() {
    int came = 0;
    for (const uint64_t seed : {1, 2, 3}) {
        World w(seed);
        Bot us(1, false, true, 1), them(2);
        std::optional<Journal> record;
        struct Known { int name, life, falls, born; uint32_t seed; };
        std::vector<Known> before;
        size_t lives = 0, buried = 0;
        std::array<bool, static_cast<size_t>(Tech::Count)> tech{};
        uint32_t left = 0;
        while (w.day() < 26 && !w.north()) {
            before.clear();
            for (const Entity& e : w.entities()) if (e.owner == 1 && isHuman(e.type) && !e.downed()) before.push_back({static_cast<int>(e.name), e.life, e.falls, static_cast<int>(e.born), e.seed});
            lives = w.player(1).lives.size(), buried = w.player(1).fallen.size(), left = w.now();
            std::copy(std::begin(w.player(1).tech), std::end(w.player(1).tech), tech.begin());
            if (w.dayTick() == 10 && w.canGo(1) != Deny::TooSoon) record.emplace(w), w.record(&*record);
            us.think(w);
            them.think(w);
            w.tick();
            if (!w.north()) w.clearEvents();
        }
        if (!w.north()) continue;
        ++came;
        const Player& pl = w.player(1);
        CHECK(std::any_of(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == Event::North && e.value == 1; }));
        w.clearEvents();
        CHECK(w.now() > left && w.now() % kDayTicks == 0 && pl.pop == static_cast<int>(before.size()) && pl.marching && !w.campOf(1));
        CHECK(pl.lives.size() == lives && pl.fallen.size() == buried && std::equal(tech.begin(), tech.end(), std::begin(pl.tech)));
        if (pl.wood > pl.pop * 60 || pl.stone > 10) std::printf("  seed %d: wood %d stone %d, %d people\n", static_cast<int>(seed), pl.wood, pl.stone, pl.pop);
        CHECK(pl.wood <= pl.pop * 60 && pl.stone <= 10 && w.canPlace(1, Type::Hearth, {}) == false);
        for (const Known& k : before) {
            const Entity* e = w.bodyOf(1, k.life);
            CHECK(std::none_of(w.entities().begin(), w.entities().end(), [&](const Entity& o) { return (o.type == Type::Mammoth || o.type == Type::Wolf || o.type == Type::Lion || o.type == Type::Bear) && distance(o.pos, e->pos) < 7; }));       // not into the middle of a herd
            CHECK(e && static_cast<int>(e->name) == k.name && e->seed == k.seed && e->falls == k.falls && static_cast<int>(e->born) == k.born);
            const Life& l = pl.lives[static_cast<size_t>(k.life)];
            CHECK(!l.gone && !l.story.empty() && l.story.back().kind == Moment::North && !told(pl, k.life, l.story.back()).empty());
        }
        // Whoever is struck down in the very moment of leaving is not left behind.
        if (record) if (Journal::Replay eve = record->replay(left); eve.world && eve.world->canGo(1) == Deny::None) {
            World& there = *eve.world;
            there.record(nullptr);
            there.apply({.kind = Command::North, .player = 1, .units = {there.campOf(1)->id}, .type = Type::Tree});
            Entity* lies = const_cast<Entity*>(first(there, Type::Gatherer, 1));
            lies->task = Task::Down, lies->downedAt = there.now();
            there.clearEvents();
            there.tick();
            CHECK(!there.north() && there.player(1).leaving == Type::Count);
            CHECK(std::any_of(there.events().begin(), there.events().end(), [](const Event& e) { return e.kind == Event::Denied && e.value == static_cast<int>(Deny::Helpless); }));
        }
        // Saved in the new land it carries on alike, and the record of the match runs right through the move.
        const std::vector<uint8_t> bytes = w.save();
        std::optional<World> copy = World::load(bytes);
        CHECK(copy && copy->save() == bytes);
        if (!copy) return;
        Bot again(1, false, true, 1), other(2), fresh(2);
        again.remember(us.memory());
        for (int i = 0; i < 4000; ++i) {
            us.think(w), other.think(w), w.tick(), w.clearEvents();
            again.think(*copy), fresh.think(*copy), copy->tick(), copy->clearEvents();
            if (i % 200 == 0) CHECK(w.checksum() == copy->checksum());
            if (i % 50 == 0) CHECK(std::count_if(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.type == Type::Hearth && e.owner == 1; }) <= 1);     // a wolf may call them away: then back to this one
        }
        CHECK(w.campOf(1) && pl.alive && !w.player(1).marching);
        CHECK(record && record->orders.size() > 3);
        if (record) {
            const Journal::Replay same = record->replay();
            CHECK(same.world && !same.strayed && same.world->north() == 1);
        }
    }
    CHECK(came >= 2);
}

// Where the ice is open somebody sits without stirring. A seal that sees people walk is gone before they come near.
static void sealsAreWaitedFor() {
    int caught = 0, dived = 0;
    for (const uint64_t seed : {1, 2, 3}) {
        World w(seed, Land::Valley, false, kFarthest);
        const Vec2 home = w.campOf(1)->pos;
        const Map::Hole* hole = &w.map().holes.front();
        for (const Map::Hole& h : w.map().holes) if (distance(h.shore, home) < distance(hole->shore, home)) hole = &h;
        std::vector<Id> hunters;
        for (const Entity& e : w.entities()) if (e.owner == 1 && e.type == Type::Hunter) hunters.push_back(e.id);
        Command c = order(1, Command::Seals, hunters.front());
        c.units = hunters;
        c.at = hole->shore;
        w.apply(c);
        const int fat = w.player(1).parts.fat;
        for (int i = 0; i < 2 * kDayTicks; ++i) {
            w.tick();
            for (const Event& e : w.events()) dived += e.kind == Event::Dived, caught += e.kind == Event::Death && e.type == Type::Seal;
            w.clearEvents();
        }
        CHECK(w.player(1).parts.fat > fat);
    }
    std::printf("  %d seals caught, %d dived\n", caught, dived);
    CHECK(caught >= 3 && dived > 0);

    World w(1, Land::Valley, false, kFarthest);            // and now somebody walks up to one
    while (!first(w, Type::Seal, 0)) w.tick(), w.clearEvents();
    const Entity* seal = first(w, Type::Seal, 0);
    const Id prey = seal->id;
    Entity* who = const_cast<Entity*>(first(w, Type::Gatherer, 1));
    who->pos = who->prev = seal->pos + normalize(seal->pos - seal->home) * 9;
    Command walk = order(1, Command::Move, who->id);
    walk.at = seal->pos;
    w.apply(walk);
    for (int i = 0; i < 200; ++i) w.tick(), w.clearEvents();
    CHECK(!w.find(prey));
}

// Fat in a hollow stone keeps one roof warm without a stick of wood, as long as somebody is in there and the fat lasts.
static void lampsBurnFat() {
    for (const bool lit : {true, false}) {
        World w(2);
        Bot bot(1);
        Player& pl = const_cast<Player&>(w.player(1));
        while (w.day() < 5) {                               // well into the first winter
            bot.think(w);
            w.tick();
            w.clearEvents();
        }
        for (const Entity& e : w.entities()) if (e.type == Type::Hearth || e.type == Type::Campfire) const_cast<Entity&>(e).fuel = 0;
        pl.wood = 0, pl.parts.bone = 0;
        pl.tech[static_cast<size_t>(Tech::Lamps)] = true;
        pl.saveFat = !lit;
        pl.parts.fat = 400;
        const Entity* roof = nullptr;
        for (const Entity& e : w.entities()) if (e.owner == 1 && isRoof(e.type) && e.built()) roof = &e;
        CHECK(roof);
        if (!roof) return;
        Entity* who = const_cast<Entity*>(first(w, Type::Gatherer, 1, [&](const Entity& e) { return !e.downed() && !w.child(e); }));
        Command in = order(1, Command::Rest, who->id);
        in.target = roof->id;
        who->pos = who->prev = roof->pos + Vec2{0, 2};
        who->warmth = kWarm;
        w.apply(in);
        const Id id = who->id;
        bool shone = false;
        int least = kWarm;
        for (int i = 0; i < 1100; ++i) {                    // the rest of the night, until they get up
            pl.food = 2000, pl.wood = 0, pl.parts.bone = 0;
            w.tick();
            w.clearEvents();
            shone |= w.lampLit(*roof);
            const Entity* e = w.find(id);
            least = std::min(least, e ? e->warmth : 0);
        }
        std::printf("  lamps %s: %d of 400 fat left, the coldest moment %d\n", lit ? "lit" : "out", pl.parts.fat, least);
        CHECK(shone == lit && (pl.parts.fat < 380) == lit);
        CHECK(lit ? least > 950 : least < 900);
        if (!lit) continue;                                 // and in the hearth it burns low, until there is something better again
        const Entity* hearth = first(w, Type::Hearth, 1);
        CHECK(hearth && hearth->lit() && hearth->burnt);
        for (int i = 0; hearth && i < 200; ++i) pl.wood = 0, pl.parts.bone = 20, w.tick(), w.clearEvents();
        CHECK(hearth && hearth->lit() && !hearth->burnt);
    }
}

// Everybody belongs to somebody: two families to begin with, children of a couple, no couple of one blood, and those who are left mourn.
static void familiesHold() {
    int born = 0, couples = 0, nursed = 0, lines = 0;
    for (const uint64_t seed : {1, 2, 3, 4}) {
        World w(seed);
        Bot one(1), two(2);
        for (int p = 1; p < kPlayers; ++p) {
            int pairs = 0, old = 0, grownChild = 0;
            for (const Entity& e : w.entities()) old += e.owner == p && isHuman(e.type) && e.old;
            for (const Life& l : w.player(p).lives) pairs += l.mate >= 0, grownChild += l.mother >= 0 && l.father >= 0;
            CHECK(w.player(p).lives.size() == 6 && pairs == 4 && old == 1 && grownChild == 1 && w.motherToBe(p, 1) >= 0 && w.motherToBe(p, 2) < 0);
        }
        while (w.day() < 8) {
            one.think(w);
            two.think(w);
            w.tick();
            for (const Event& e : w.events()) {
                if (e.kind == Event::Paired) ++couples;
                if (e.kind == Event::Sick && e.who) { ++nursed; CHECK(kinship(w.player(e.player), w.find(e.target)->life, w.find(e.who)->life) != Kin::None); }
                if (e.kind != Event::Born) continue;
                const Player& p = w.player(e.player);
                const Life& l = p.lives[static_cast<size_t>(w.find(e.target)->life)];
                CHECK(l.mother >= 0 && l.father >= 0 && her(p.lives[static_cast<size_t>(l.mother)].name) && !her(p.lives[static_cast<size_t>(l.father)].name) && w.bodyOf(e.player, l.mother));
                ++born;
            }
            w.clearEvents();
        }
        for (int k = 1; k < kPlayers; ++k) {
            const Player& p = w.player(k);
            for (int i = 0; i < static_cast<int>(p.lives.size()); ++i) {
                const Life& l = p.lives[static_cast<size_t>(i)];
                CHECK(!l.gone == (w.bodyOf(k, i) != nullptr));
                CHECK(l.mate < 0 || l.mother < 0 || (l.mother != p.lives[static_cast<size_t>(l.mate)].mother && l.mother != l.mate && l.father != l.mate));
                for (const Moment& m : l.story) { ++lines; CHECK(!told(p, i, m).empty() && (m.day >= l.day || l.from >= 0)); }
            }
        }
    }
    CHECK(born > 40 && couples > 4 && nursed > 0 && lines > 200);

    // Someone dies far from help: only their own people mourn for a day, and work half as fast.
    World w(1);
    Entity* dead = const_cast<Entity*>(first(w, Type::Hunter, 1));
    const int gone = dead->life, mate = w.player(1).lives[static_cast<size_t>(gone)].mate;
    dead->task = Task::Down;
    dead->downedAt = 1;
    dead->harm = Cause::Cold;
    dead->pos += Vec2{40, 0};
    while (!w.player(1).lives[static_cast<size_t>(gone)].gone && w.now() < 3000) w.tick();
    int near = 0, others = 0;
    for (const Entity& e : w.entities()) {
        if (!isHuman(e.type) || e.owner != 1) continue;
        const bool own = kinship(w.player(1), gone, e.life) != Kin::None;
        CHECK(own == (e.missing > w.now()));
        ++(own ? near : others);
    }
    CHECK(near >= 1 && others >= 3);
    CHECK(kinOf(w.player(1), mate).find(her(w.player(1).lives[static_cast<size_t>(mate)].name) ? "widow of" : "widower of") != std::string::npos);
    const std::string last = told(w.player(1), mate, w.player(1).lives[static_cast<size_t>(mate)].story.back());
    std::printf("  %d born, %d couples, %d children nursed by their own, %d lines of story; %d of %d mourn: %s\n", born, couples, nursed, lines, near, near + others, last.c_str());
    CHECK(last.find("to the cold") != std::string::npos);
    const std::optional<World> again = World::load(w.save());
    CHECK(again && again->checksum() == w.checksum() && kinOf(again->player(1), mate) == kinOf(w.player(1), mate));
}

// Beads are strung and given, the others give back, friends do not raid, and a blow ends it.
static void giftsMakeFriends() {
    int befriended = 0, returned = 0, robbed = 0, strung = 0, asked = 0, over = 0, met = 0;
    for (const uint64_t seed : {5, 6, 7, 8}) {
        World w(seed, Land::Valley, true);
        Bot one(1, false, true), two(2);
        while (w.day() < 12) {
            one.think(w);
            two.think(w);
            if (w.dayTick() == kDayTicks * 40 / 100)                // the computer mostly gives furs: ask for a strand every day
                if (const Entity* floor = first(w, Type::Workshop, 1)) const_cast<Player&>(w.player(1)).parts.bone += 4, ++asked, w.apply({.kind = Command::Beads, .player = 1, .units = {floor->id}});
            w.tick();
            const std::vector<Event> news = w.events();
            w.clearEvents();
            for (const Event& e : news) {
                if (e.player != 1) continue;
                strung += e.kind == Event::Beaded;
                returned += e.kind == Event::Given;
                befriended += e.kind == Event::Befriended && e.value;
                if (e.kind == Event::Robbed) { ++robbed; CHECK(!w.player(2).friends); }
            }
            for (int p = 1; p < kPlayers; ++p) CHECK(w.player(p).beads >= 0 && std::abs(w.player(p).regard) <= 100);
        }
        met += w.player(1).met;
        const std::optional<World> again = World::load(w.save());
        CHECK(again && again->player(2).regard == w.player(2).regard && again->checksum() == w.checksum());
        // A visitor called away brings the gift home.
        const Player before = w.player(1);
        if (before.beads && w.canGive(1, Gift::Beads) == Deny::None) {
            w.apply({.kind = Command::Give, .player = 1});
            for (const Entity& e : w.entities()) if (e.type != Type::None && e.owner == 1 && e.gift == Gift::Beads) { w.apply({.kind = Command::Stop, .player = 1, .units = {e.id}}); break; }
            w.tick();
            CHECK(w.player(1).beads == before.beads);
        }
        if (!w.player(2).friends) continue;
        while (w.night() || w.dayTick() < kDayTicks * 30 / 100) w.tick();
        const Id host = first(w, Type::Gatherer, 2)->id, guest = (first(w, Type::Hunter, 1) ? first(w, Type::Hunter, 1) : first(w, Type::Gatherer, 1))->id;
        const_cast<Entity*>(w.find(guest))->pos = w.find(host)->pos + Vec2{1, 1};
        for (int t = 0; t < 1200 && w.player(2).friends; ++t) {
            if (t % 100 == 0) w.apply({.kind = Command::Target, .player = 1, .units = {guest}, .target = host});
            w.tick();
        }
        over += !w.player(2).friends;
    }
    std::printf("  %d strands strung, befriended %d times, %d gifts returned, robbed %d times, %d friendships ended by a spear\n", strung, befriended, returned, robbed, over);
    CHECK(strung > 0 && strung * 2 >= asked && met == 4 && befriended >= 2 && returned >= 2 && over);
}

// The dead are carried home and buried, with what the living give them; whoever lies too far away is left.
static void theDeadAreBuried() {
    for (const int far : {0, 1}) {
        World w(4);
        Bot one(1, false), two(2, false);
        while (w.day() < 2 || w.dayTick() < kDayTicks * 30 / 100) { one.think(w); two.think(w); w.tick(); w.clearEvents(); }
        Entity* e = const_cast<Entity*>(first(w, Type::Gatherer, 1));
        const Vec2 camp = first(w, Type::Hearth, 1)->pos;
        const uint16_t name = e->name;
        if (far) for (int r = 48; r < 75; ++r) if (const Tile t = tileOf(camp + Vec2{r, 0}); Map::inside(t) && w.walkable(t)) { e->pos = center(t); break; }
        e->task = Task::Down;
        e->downedAt = 1;
        const_cast<Player&>(w.player(1)).beads = 1;
        const_cast<Player&>(w.player(1)).wood += kGraveSpear.wood, const_cast<Player&>(w.player(1)).stone += kGraveSpear.stone;     // whatever this tribe has just spent
        w.tick();
        const Entity* g = first(w, Type::Grave, 1);
        CHECK(g && g->name == name && g->rite == Rite::Lying);
        const Id grave = g->id;
        w.apply({.kind = Command::Lay, .player = 1, .units = {grave}});
        w.apply({.kind = Command::Lay, .player = 1, .units = {grave}});     // one strand is all there is
        w.apply({.kind = Command::Lay, .player = 1, .units = {grave}, .type = Type::Hunter});
        CHECK(w.player(1).beads == 0 && w.find(grave)->goods == (kWithBeads | kWithSpear));
        bool buried = false, left = false, carried = false;
        int mourners = 0, waited = 0;
        int grief = w.player(1).grief;
        while (!buried && !left && ++waited < kDayTicks * 2) {
            w.clearEvents();
            w.tick();
            if (far) for (const Entity& p : w.entities()) CHECK(p.type == Type::None || p.owner != 1 || p.task != Task::Bury || p.target != grave);     // others may die meanwhile
            carried |= w.find(grave)->rite == Rite::Carried;
            if (waited == 40) CHECK(w.player(1).unburied >= 1);
            if (waited == 200) { const std::optional<World> again = World::load(w.save()); CHECK(again && again->checksum() == w.checksum()); }
            int now = 0;
            for (const Entity& p : w.entities()) now += p.type != Type::None && p.task == Task::Mourn;
            mourners = std::max(mourners, now);
            for (const Event& v : w.events()) if (v.kind == Event::Death && v.player == 1 && isHuman(v.type)) grief += kGriefTicks;     // and are mourned as well
            for (const Event& v : w.events()) { buried |= v.kind == Event::Buried && v.target == grave; left |= v.kind == Event::Unburied && v.target == grave; }
        }
        std::printf("  %s: %s after %d s, %d stood by, grief %d -> %d s\n", far ? "far away" : "near", buried ? "buried" : "left", waited / kTicksPerSecond, mourners, grief / kTicksPerSecond, w.player(1).grief / kTicksPerSecond);
        CHECK(buried == !far && left == far);
        for (int i = 0; i < 40; ++i) w.tick();
        CHECK(!w.find(grave)->unburied());
        if (far) { CHECK(w.player(1).beads == 1 && w.player(1).grief > grief / 2); continue; }
        CHECK(carried && mourners > 0 && distance(w.find(grave)->pos, camp) < 13 && w.player(1).grief < grief / 2);
        CHECK(std::any_of(w.player(1).deeds.begin(), w.player(1).deeds.end(), [&](const Deed& d) { return d.kind == Deed::Buried && d.who == name; }));
    }
}

// Whoever dies with an enemy beside them is a grave from that moment on, and not a person who weighs up a fight.
static void dyingBesideAnEnemy() {
    World w(2);
    while (w.now() < 2400) w.tick();                                // later than anybody can lie waiting for help
    Entity* e = const_cast<Entity*>(first(w, Type::Gatherer, 1));
    const Id foe = first(w, Type::Hunter, 2)->id;
    for (int i = 0; i < 40; ++i) {                                  // whatever tick the reckoning falls on
        w.tick();
        CHECK(w.find(foe));
        if (!w.find(foe)) break;
        if (!isHuman(e->type)) e = const_cast<Entity*>(first(w, Type::Gatherer, 1));
        if (!e) break;
        const_cast<Entity*>(w.find(foe))->pos = e->pos + Vec2{1, 0};
        const_cast<Entity*>(w.find(foe))->aggressive = true;
        e->task = Task::Down;
        e->downedAt = 1;
    }
    CHECK(w.player(1).fallen.size() > 2);
    std::printf("  %d died\n", static_cast<int>(w.player(1).fallen.size()));
}

// Four foragers and a cave bear: those who go for it are lost, those who stand together are not; and who backs off is left alone.
static void beastsRespectARing() {
    struct Tally { int downed = 0, spitted = 0, driven = 0, warned = 0; };
    auto meet = [](uint64_t seed, Type beast, int beasts, Type who, int n, Command::Kind kind, int apart) {
        World w(seed);
        const Setup s{w};
        const Vec2 home = center(w.map().start[1]), at = s.around(home, 21);
        auto put = [&](Type t, Vec2 p, int count) {
            std::vector<uint32_t> before;
            for (const Entity& e : w.entities()) if (e.type != Type::None) before.push_back(e.id.v);
            s.herd(t, p, count);
            std::vector<Id> out;
            for (const Entity& e : w.entities()) if (e.type != Type::None && std::find(before.begin(), before.end(), e.id.v) == before.end()) out.push_back(e.id);
            return out;
        };
        const std::vector<Id> them = put(beast, at, beasts), us = put(who, at + normalize(home - at) * apart, n);
        for (const Id i : us) const_cast<Entity*>(w.find(i))->owner = 1;
        Command c{.kind = kind, .player = 1, .units = us, .target = them[0]};
        w.apply(c);
        Tally t;
        for (int i = 0; i < 1200; ++i) {
            w.tick();
            for (const Event& e : w.events()) {
                const bool ours = std::find(us.begin(), us.end(), e.target) != us.end() || std::find(us.begin(), us.end(), e.who) != us.end();
                t.downed += ours && e.kind == Event::Downed && e.cause == Cause::Claws;
                t.spitted += ours && e.kind == Event::Impaled;
                t.driven += ours && e.kind == Event::DrivenOff;
                t.warned += ours && e.kind == Event::Stalked;
            }
            w.clearEvents();
        }
        return t;
    };
    Tally rash, ring, wolves;
    auto add = [](Tally& a, const Tally& b) { a.downed += b.downed, a.spitted += b.spitted, a.driven += b.driven, a.warned += b.warned; };
    for (uint64_t seed = 1; seed <= 40; ++seed) {               // over 220 valleys the ring lost a quarter as many
        add(rash, meet(seed, Type::Bear, 1, Type::Gatherer, 4, Command::Target, 7));
        add(ring, meet(seed, Type::Bear, 1, Type::Gatherer, 4, Command::Hold, 3));
        add(wolves, meet(seed, Type::Wolf, 3, Type::Hunter, 3, Command::Hold, 4));
    }
    std::printf("  bear: %d down attacking, %d in a ring (%d ran onto a spear, %d gave up after %d warnings); wolves: %d down, %d packs gave up\n",
                rash.downed, ring.downed, ring.spitted, ring.driven, ring.warned, wolves.downed, wolves.driven);
    CHECK(rash.downed > 60 && ring.downed * 5 < rash.downed * 2);
    CHECK(ring.warned > 0 && ring.driven > 0);
    CHECK(wolves.downed <= 2 && wolves.driven > 0);
}

// Wolves come upon somebody just outside the firelight. Those near by close ranks, with a child of theirs in the middle.
// Nobody comes from further off, and a child who stands in the light of the fire stays there.
static void childrenStayByTheFire() {
    int staged[2] = {};
    for (uint64_t seed = 1; seed <= 24; ++seed)
        for (const bool struck : {false, true}) {                   // the pack is seen in time, or it is already upon them
            World w(seed);
            const Setup s{w};
            const Vec2 fire = first(w, Type::Hearth, 1)->pos;
            std::vector<Entity*> us;
            for (const Entity& e : w.entities()) if (isHuman(e.type) && e.owner == 1) us.push_back(const_cast<Entity*>(&e));
            std::stable_sort(us.begin(), us.end(), [](const Entity* a, const Entity* b) { return a->type == Type::Gatherer && b->type != Type::Gatherer; });
            CHECK(us.size() >= 5 && us[4]->type == Type::Gatherer);
            for (const Vec2 out : {Vec2{1, 0}, Vec2{0, 1}, Vec2{-1, 0}, Vec2{0, -1}}) {
                const Vec2 side{out.y, -out.x};
                // Steps from the fire, and to the side: the one they are after, a neighbour, somebody too far off, a child by the fire, one at the edge of the light, one out there too.
                const Vec2 at[] = {fire + out * 11, fire + out * 7, fire + out * 4 + side, fire + out * 4 - side, fire + out * 7 + side, fire + out * 11 + side * 1.5_fx};
                const Vec2 den = fire + out * (struck ? 11.8_fx : 13.5_fx);
                auto open = [&](Vec2 p) { return w.map().passableGround(tileOf(p)) && !w.map().water(tileOf(p)); };
                if (us.size() < 6 || !open(den) || !std::all_of(std::begin(at), std::end(at), open)) continue;
                for (size_t i = 0; i < 6; ++i) {
                    us[i]->pos = us[i]->prev = at[i];
                    us[i]->type = Type::Gatherer;
                    us[i]->grownAt = i < 3 ? 0 : w.now() + kChildTicks;
                }
                const Id prey = us[0]->id;
                std::vector<Id> ids;
                for (const Entity* e : us) ids.push_back(e->id);
                s.herd(Type::Wolf, den, 2);
                if (struck)
                    for (const Entity& e : w.entities())
                        if (e.type == Type::Wolf && distance(e.pos, den) < 3) { Entity& b = const_cast<Entity&>(e); b.task = Task::Attack; b.target = prey; }
                bool seen = false;
                for (int i = 0; i < 60 && !seen; ++i) {
                    w.clearEvents();
                    w.tick();
                    for (const Event& e : w.events()) seen |= e.kind == (struck ? Event::Hit : Event::Stalked) && e.target == prey;
                }
                if (!seen) break;
                ++staged[struck];
                auto called = [&](size_t i) { return w.find(ids[i])->task == Task::Hold; };
                CHECK(called(0) || w.find(prey)->task == Task::Attack);  // with enough of them about it strikes back
                CHECK((called(1) && called(5)) || (w.find(prey)->task == Task::Attack && w.find(ids[1])->task == Task::Attack));      // ... both of them
                CHECK(!called(2) && !called(3) && !called(4));
                break;
            }
        }
    std::printf("  %d packs seen in time, %d already upon them\n", staged[0], staged[1]);
    CHECK(staged[0] >= 4 && staged[1] >= 4);
}

static void raidsDecideMatches() {
    World w(3);
    Bot b(2, true);  // player 1 never lifts a finger
    int i = 0;
    for (; i < 40 * 60 * 20 && w.player(1).alive; ++i) {
        b.think(w);
        w.tick();
        w.clearEvents();
    }
    std::printf("  undefended camp fell after %d:%02d\n", i / 1200, i / 20 % 60);
    CHECK(!w.player(1).alive);
    CHECK(w.player(2).alive);
}

// sim_tests [case] [seed]
// Saved in the thick of it and loaded again, a match must go on as if nothing had happened.
static void savedWorldsCarryOn() {
    World w(3);
    Bot a(1), b(2);
    auto step = [](World& world, Bot& one, Bot& two) {
        one.think(world);
        two.think(world);
        world.tick();
        world.clearEvents();
    };
    for (int at : {0, 37, 9013, 24551}) {
        while (static_cast<int>(w.now()) < at) step(w, a, b);
        const std::vector<uint8_t> bytes = w.save();
        std::optional<World> copy = World::load(bytes);
        CHECK(copy.has_value());
        if (!copy) return;
        CHECK(copy->save() == bytes);
        Bot c(1), d(2);
        c.remember(a.memory());
        d.remember(b.memory());
        for (int i = 0; i < 2500; ++i) {
            step(w, a, b);
            step(*copy, c, d);
            if (w.checksum() != copy->checksum()) { CHECK(!"the loaded world went its own way"); return; }
        }
        CHECK(copy->save() == w.save());

        std::vector<uint8_t> bad = bytes;
        bad[bad.size() / 2] ^= 1;
        CHECK(!World::load(bad));
        bad = bytes;
        bad.resize(bad.size() / 3);
        CHECK(!World::load(bad));
    }
    CHECK(!World::load({}));
}

// Two ways over the mountains. With the middle of one shut, people can still walk the other, past caves, trees and
// boulders: whoever has chosen a way can count on it, in every world.
static void everyRangeCanBeCrossed() {
    for (uint64_t seed = 1; seed <= 24; ++seed) {
        const World w(seed, Land::Crossing);
        const Map& map = w.map();
        CHECK(map.ways.size() == 2 && !w.player(2).alive);
        Fixed high[2];
        for (size_t k = 0; k < 2; ++k) {
            for (const Tile t : map.ways[k]) high[k] = max(high[k], map.height(t));
            std::vector<bool> been(static_cast<size_t>(Map::N * Map::N));
            auto shut = [&](Tile t) { return std::any_of(map.ways[1 - k].begin() + 4, map.ways[1 - k].begin() + 9, [&](Tile o) { return distance(center(o), center(t)) < 9; }); };
            std::vector<Tile> next{tileOf(first(w, Type::Gatherer, 1)->pos)};
            bool there = false;
            while (!next.empty() && !there) {
                const Tile t = next.back();
                next.pop_back();
                there = distance(center(t), center(map.start[2])) < 4;
                for (const Tile n : {Tile{t.x + 1, t.y}, Tile{t.x - 1, t.y}, Tile{t.x, t.y + 1}, Tile{t.x, t.y - 1}})
                    if (Map::inside(n) && !been[static_cast<size_t>(Map::idx(n))] && w.walkable(n) && !shut(n)) {
                        been[static_cast<size_t>(Map::idx(n))] = true;
                        next.push_back(n);
                    }
            }
            if (!there) std::printf("  world %d: way %d is shut\n", static_cast<int>(seed), static_cast<int>(k));
            CHECK(there);
        }
        CHECK(high[0] > kSnowLine && high[1] < 4);          // one through snow, one below the trees
    }
}

// Packing up: nothing is made from nothing, the load is what they can carry, and a new hearth ends the march.
static void aCampIsPackedUp() {
    for (const Type most : {Type::BerryBush, Type::Tree, Type::None}) {
        World w(2, Land::Crossing);
        const Player& p = w.player(1);
        const int food = p.eats() + p.raw, wood = p.wood + first(w, Type::Hearth, 1)->fuel;
        Command c = order(1, Command::Pack, first(w, Type::Hearth, 1)->id);
        c.type = most;
        w.apply(c);
        CHECK(p.marching && !first(w, Type::Hearth, 1));
        CHECK(p.eats() + p.raw <= food && p.wood <= wood && p.food >= 0 && p.wood >= 0);
        CHECK(w.laden(1) <= 1 && w.laden(1) > (most == Type::None ? 0.3_fx : 0.6_fx));
        CHECK(p.embers > 0);
        for (int i = 0; i < 200; ++i) { w.tick(); w.clearEvents(); }
        CHECK(p.alive);                                      // no hearth is no defeat on the march
    }
    World w(2, Land::Crossing);
    Command c = order(1, Command::Pack, first(w, Type::Hearth, 1)->id);
    c.type = Type::Tree;
    w.apply(c);
    c = order(1, Command::Build, first(w, Type::Gatherer, 1)->id);
    c.type = Type::Hearth;
    c.at = center(w.map().start[1]);
    w.apply(c);
    for (int i = 0; i < 6000 && w.player(1).marching; ++i) { w.tick(); w.clearEvents(); }
    CHECK(!w.player(1).marching && first(w, Type::Hearth, 1));
}

// Tired people in the snow slip; whoever falls lands on ground they can leave again; and careless marches cost lives.
static void peopleFallAndFindTheirFeet() {
    int slips = 0, hurt = 0, stranded = 0;
    for (const uint64_t seed : {1, 2, 3}) {
        World w(seed, Land::Crossing);
        Leader leader = kLeaders[0];
        std::map<uint32_t, bool> falling;
        for (int i = 0; i < 9000 && w.player(1).alive && !w.player(1).arrived; ++i) {
            leader.think(w);
            w.tick();
            for (const Event& e : w.events()) { slips += e.kind == Event::Slipped; hurt += e.kind == Event::Tumbled && e.value > 0; }
            w.clearEvents();
            for (const Entity& e : w.entities()) {
                if (e.type == Type::None || !isMobile(e.type)) continue;
                if (falling[e.id.v] && !e.airborne) stranded += !w.walkable(tileOf(e.pos));
                falling[e.id.v] = e.airborne;
            }
        }
    }
    std::printf("  %d slips, %d of them hurt, %d stranded\n", slips, hurt, stranded);
    CHECK(slips > 5 && hurt > 0 && !stranded);
}

// A well-led group arrives; saved and loaded on the way, the journey goes on in exactly the same way.
static void aJourneyEndsWell() {
    int arrived = 0;
    for (const uint64_t seed : {1, 2, 3, 4}) {
        World w(seed, Land::Crossing);
        Leader leader = kLeaders[9];
        std::optional<World> copy;
        std::optional<Leader> second;
        while (w.player(1).alive && !w.player(1).arrived && w.now() < 5 * kDayTicks) {
            leader.think(w);
            w.tick();
            w.clearEvents();
            if (!copy && w.player(1).marching && w.player(1).farthest > 30) { copy = World::load(w.save()); second = leader; CHECK(copy.has_value()); }
            else if (copy && w.now() % 4 == 0) {
                while (copy->now() < w.now()) { second->think(*copy); copy->tick(); copy->clearEvents(); }
            }
        }
        if (copy) {
            while (copy->now() < w.now()) { second->think(*copy); copy->tick(); copy->clearEvents(); }
            CHECK(copy->checksum() == w.checksum());
        }
        const Player& p = w.player(1);
        for (int i : p.fallen) CHECK(p.lives[static_cast<size_t>(i)].gone);
        if (p.arrived) { ++arrived; CHECK(p.there == p.pop && p.farthest == 100); }
    }
    std::printf("  %d of 4 arrived\n", arrived);
    CHECK(arrived > 0);
}

// Record a match, write it down, read it back, play it again: nothing may differ. And a tampered record must be noticed.
static void recordedMatchesReplay() {
    World w(6);
    Bot a(1), b(2);
    for (int i = 0; i < 700; ++i) { a.think(w); b.think(w); w.tick(); w.clearEvents(); }
    Journal j(w);
    w.record(&j);
    for (int i = 0; i < 5000; ++i) { a.think(w); b.think(w); w.tick(); w.clearEvents(); }
    CHECK(j.orders.size() > 10);
    const auto file = std::filesystem::temp_directory_path() / "ensemble-test.match";
    CHECK(j.write(file));
    std::optional<Journal> read = Journal::read(file);
    std::filesystem::remove(file);
    CHECK(read.has_value());
    if (!read) return;
    const Journal::Replay same = read->replay();
    CHECK(same.world && !same.strayed);
    CHECK(same.world->now() >= 5600);
    // It ends where the match ended, not with the last order; and an order that no time has passed after does it no harm.
    for (int i = 0; i < 37; ++i) { w.tick(); w.clearEvents(); }
    j.upTo(w);
    CHECK(j.replay().world->now() == w.now() && !j.replay().strayed);
    w.apply(order(1, Command::Stop, first(w, Type::Gatherer, 1)->id));
    j.upTo(w);
    for (int i = 0; i < 37; ++i) { w.tick(); w.clearEvents(); }
    j.upTo(w);
    CHECK(j.replay().world->now() == w.now() && !j.replay().strayed);
    std::erase_if(read->orders, [](const Journal::Order& o) { return o.command.player == 1; });
    CHECK(read->replay().strayed != 0);
}

// Orders with absurd contents do nothing worse than nothing.
static void absurdOrdersAreHarmless() {
    World w(5);
    const Id g = first(w, Type::Gatherer, 1)->id, h = first(w, Type::Hearth, 1)->id;
    for (int64_t raw : {int64_t{1} << 40, INT64_MAX, INT64_MIN})
        for (int k = 0; k <= Command::Rest + 1; ++k)
            for (int t : {0, 1, static_cast<int>(Type::Hut), static_cast<int>(Type::Count), 255}) {
                Command c;
                c.kind = static_cast<Command::Kind>(k);
                c.player = 1;
                c.units = {k == Command::Rally || k == Command::Train ? h : g};
                c.at = {Fixed::fromRaw(raw), Fixed::fromRaw(-(raw / 2))};
                c.type = static_cast<Type>(t);
                c.tech = static_cast<Tech>(t);
                w.apply(c);
                w.tick();
            }
    CHECK(Map::inside(tileOf(w.find(g)->pos)));
}

// What harms a tribe has to be told, or nobody can do anything about it, nor learn from it. Found by an agent who played as a newcomer.
static void nothingHappensInSilence() {
    int crushed = 0;
    for (const uint64_t seed : {3, 5, 13}) {
        World w(seed);
        Bot us(1), them(2);
        std::map<uint32_t, int> strength;
        while (w.day() < 4) {
            us.think(w), them.think(w);
            w.tick();
            for (const Entity& e : w.entities()) {
                if (!e.owner || !isBuilding(e.type) || !e.built()) continue;
                int& was = strength[e.id.v];
                const bool told = std::any_of(w.events().begin(), w.events().end(), [&](const Event& v) { return v.target == e.id && (v.kind == Event::Hit || v.kind == Event::Crushed); });
                if (e.hp < was && !told) { std::printf("  valley %d, tick %d: a %s goes from %d to %d and nobody says why\n", static_cast<int>(seed), static_cast<int>(w.now()), def(e.type).name, was, e.hp); CHECK(false); }
                crushed += e.hp < was;
                was = e.hp;
            }
            w.clearEvents();
        }
    }
    CHECK(crushed > 0);                                             // or this has tested nothing

    // A shoal behind trees: whoever is sent there comes back with nothing, and has to hear why.
    int cut = 0;
    World w(31);
    w.tick();
    const Entity* g = first(w, Type::Gatherer, 1);
    for (const Entity& e : w.entities())
        if (e.type == Type::Shoal && distance(e.pos, g->pos) < 30) {
            const bool can = w.reachable(g->pos, e);
            cut += !can;
            Command c = order(1, Command::Target, g->id);
            c.target = e.id;
            w.clearEvents();
            w.apply(c);
            CHECK(can == std::none_of(w.events().begin(), w.events().end(), [](const Event& v) { return v.kind == Event::Denied && v.value == static_cast<int>(Deny::Stuck); }));
        }
    CHECK(cut > 0);                                                 // in this valley one is

    // A child that is told to cut wood goes on with what it did, and says why.
    const_cast<Entity*>(g)->grownAt = w.now() + 1000;
    const_cast<Entity*>(g)->born = w.now();
    if (w.child(*g)) {
        Command c = order(1, Command::Target, g->id);
        c.target = closest(w, Type::Tree, g->pos)->id;
        w.clearEvents();
        w.apply(c);
        CHECK(std::any_of(w.events().begin(), w.events().end(), [](const Event& v) { return v.kind == Event::Denied && v.value == static_cast<int>(Deny::Child); }));
    } else CHECK(false);

    // A world just loaded knows its fires before the first tick.
    const std::optional<World> again = World::load(w.save());
    CHECK(again && w.burns(1) > 0 && again->burns(1) == w.burns(1));
}

// A long life ends in the evening, by the fire, with a day's notice; those who sat there remember that, and get over it sooner.
static void livesEndByTheFire() {
    World w(1);
    for (const Entity& e : w.entities())                            // whom a beast has frightened keeps watch instead of coming to the fire: not on this evening
        if (e.type == Type::Wolf || e.type == Type::Bear || e.type == Type::Lion) const_cast<Entity&>(e).pos = const_cast<Entity&>(e).prev = const_cast<Entity&>(e).home = {4, 4};
    Bot one(1, false), two(2, false);
    const auto run = [&](auto&& until) { for (int i = 0; i < kDayTicks * 3 && !until(); ++i) { w.clearEvents(); one.think(w); two.think(w); w.tick(); } };
    run([&] { return w.day() == 2 && w.dayTick() > kDayTicks / 2; });
    Entity* old = const_cast<Entity*>(first(w, Type::Gatherer, 1, [](const Entity& e) { return e.old; }));
    CHECK(old && w.lifeOf(*old).born < -kOldAt + kDayTicks && w.lifeOf(*old).dies > kDayTicks * 4);
    if (!old) return;
    const Id who = old->id;
    const int life = old->life;
    Life& l = const_cast<Life&>(w.lifeOf(*old));
    l.dies = static_cast<int>(w.now()) + kFading + 40;              // the same time tomorrow would be noon: only for the notice
    int fading = 0, died = 0;
    run([&] { for (const Event& e : w.events()) fading += e.kind == Event::Fading && e.target == who; return fading > 0; });
    CHECK(fading == 1 && w.fading(*w.find(who)) && w.find(who)->task == Task::Move);
    run([&] { return w.dayTick() > kDayTicks * 60 / 100 && w.dayTick() < kDayTicks * 65 / 100; });
    w.apply({.kind = Command::Call, .player = 1, .units = {first(w, Type::Hearth, 1)->id}});     // tonight everybody comes to the fire
    run([&] { return w.supper(1) && std::count_if(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.type != Type::None && e.owner == 1 && e.task == Task::Supper && e.path.empty(); }) > 3; });
    CHECK(w.find(who) && w.supper(1));
    if (!w.find(who)) return;
    const_cast<Life&>(w.lifeOf(*w.find(who))).dies = static_cast<int>(w.now());
    const int grief = w.player(1).grief;
    run([&] { for (const Event& e : w.events()) died += e.kind == Event::Death && e.cause == Cause::Age; return died > 0; });
    const Player& p = w.player(1);
    CHECK(died == 1 && !w.bodyOf(1, life) && p.lives[static_cast<size_t>(life)].gone == w.day() && !p.lives[static_cast<size_t>(life)].away);
    CHECK(p.grief - grief <= kGriefTicks / 3 && p.grief > grief);
    int there = 0;
    for (const Life& k : p.lives) for (const Moment& m : k.story) there += m.kind == Moment::Farewell && m.who == life;
    std::printf("  %d of their own sat with %s at the end; %s\n", there, kNames[p.lives[static_cast<size_t>(life)].name], fate(Cause::Age));
    CHECK(there > 0);
}

// Cousins do not marry, nor an aunt her nephew, whichever fire they sit at; the grandchildren of cousins may.
static void cousinsDoNotMarry() {
    World w(1);
    std::vector<Life>& us = const_cast<Player&>(w.player(1)).lives;
    std::vector<Life>& them = const_cast<Player&>(w.player(2)).lives;
    const auto born = [](std::vector<Life>& in, int mother, int father) { in.push_back({.day = 1, .mother = mother, .father = father}); return static_cast<int>(in.size()) - 1; };
    const int gran = born(us, -1, -1), grandad = born(us, -1, -1), aunt = born(us, gran, grandad), father = born(us, gran, grandad), other = born(us, -1, -1);
    const int child = born(us, other, father), away = born(them, -1, -1);
    them[static_cast<size_t>(away)].from = aunt;                    // she married out
    const int cousin = born(them, away, born(them, -1, -1)), second = born(them, cousin, born(them, -1, -1)), third = born(us, child, born(us, -1, -1));
    CHECK(w.related(1, aunt, 1, father) && w.related(1, aunt, 1, child) && w.related(2, away, 1, child));
    CHECK(w.related(1, child, 2, cousin) && w.related(2, cousin, 1, child) && !w.related(1, other, 2, cousin));
    CHECK(!w.related(1, third, 2, second));
}

// In autumn the unmarried of both tribes sit at one fire. Two of them ask, one moves over, both tribes keep them in mind; the next one goes the other way.
static void theyMarryOut() {
    int asked = 0, won = 0, lost = 0, turns = 0;
    for (uint64_t seed = 1; seed <= 10; ++seed) {
        World w(seed);
        Bot one(1, false), two(2, false);
        one.mingles = false;
        while (w.day() < 3 || !w.meeting().on) { w.clearEvents(); one.think(w); two.think(w); w.tick(); if (w.day() > 3) break; }
        CHECK(w.meeting().on && w.reachable(w.meeting().at, *first(w, Type::Hearth, 1)) && w.reachable(w.meeting().at, *first(w, Type::Hearth, 2)));
        const std::vector<Id> single = w.unmarried(1);
        if (std::none_of(single.begin(), single.end(), [&](Id id) { const Entity& e = *w.find(id); return !e.sick && !e.downed() && (e.task == Task::Idle || e.task == Task::Gather || e.task == Task::Return); })) continue;      // the ill and whoever tends them stay
        w.apply({.kind = Command::Wed, .player = 1});               // nobody has asked yet
        w.apply({.kind = Command::Meet, .player = 1});
        CHECK(w.wentToMeet(1));
        while (w.meeting().on) {
            w.clearEvents();
            one.think(w), two.think(w), w.tick();
            if (!w.meeting().asking()) continue;
            ++asked;
            const std::optional<World> again = World::load(w.save());
            CHECK(again && again->checksum() == w.checksum() && again->meeting().asking());
            const bool win = asked % 2;
            const Id mover = win ? w.meeting().two : w.meeting().one, stays = win ? w.meeting().one : w.meeting().two;
            const int from = win ? 2 : 1, to = 3 - from, was = w.find(mover)->life, us = w.player(to).pop, them = w.player(from).pop, took = w.player(to).took, gave = w.player(from).took;
            const uint16_t name = w.find(mover)->name;
            CHECK(!w.related(from, was, to, w.find(stays)->life));
            if (w.canWed(mover) != Deny::None) {
                w.apply({.kind = Command::Wed, .player = 1, .units = {mover}});
                CHECK(w.meeting().asking() && w.find(mover)->owner == from);        // it is not their turn
                ++turns;
                w.apply({.kind = Command::Wed, .player = 1});
                CHECK(!w.meeting().asking());
                continue;
            }
            w.apply({.kind = Command::Wed, .player = 1, .units = {first(w, Type::Hearth, 1)->id}});
            CHECK(w.meeting().asking());
            World away = std::move(*World::load(w.save()));                                    // called away a moment before the answer: nobody moves who does not sit there
            away.apply({.kind = Command::Move, .player = static_cast<uint8_t>(from), .units = {mover}, .at = away.homeOf(from)});
            CHECK(away.canWed(mover) == Deny::Busy);
            away.apply({.kind = Command::Wed, .player = 1, .units = {mover}});
            CHECK(away.find(mover)->owner == from);
            World home = std::move(*World::load(w.save()));         // nobody: whoever sits there comes home
            home.apply({.kind = Command::Meet, .player = 1, .type = Type::Hearth});
            CHECK(!home.wentToMeet(1));
            for (const Entity& e : home.entities()) CHECK(e.type == Type::None || e.owner != 1 || e.task != Task::Meet);
            for (int i = 0; i < 20; ++i) home.tick();
            CHECK(!home.meeting().asking());
            w.apply({.kind = Command::Wed, .player = 1, .units = {mover}});
            const Entity &e = *w.find(mover), &mate = *w.find(stays);
            const Life &here = w.lifeOf(e), &there = w.player(from).lives[static_cast<size_t>(was)];
            CHECK(e.owner == to && mate.owner == to && here.name == name && here.from == was && here.came && here.mate == mate.life && w.lifeOf(mate).mate == e.life);
            CHECK(there.away && there.gone == w.day() && !w.bodyOf(from, was) && w.player(to).took == took + 1 && w.player(from).took == gave - 1 && w.inLaws());
            w.tick();
            CHECK(w.player(to).pop == us + 1 && w.player(from).pop == them - 1);
            (win ? won : lost) += 1;
        }
        for (int i = 0; i < 600; ++i) { w.clearEvents(); one.think(w), two.think(w), w.tick(); }
        for (const Entity& e : w.entities()) CHECK(e.type == Type::None || e.task != Task::Meet);      // everybody went home
    }
    std::printf("  asked %d times: %d came to us, %d went to them, %d times it was not their turn\n", asked, won, lost, turns);
    CHECK(won > 0 && lost > 0);
}

// The place has always been there: known to both tribes, within reach of both, and nobody builds on it. The day before the meeting everybody is
// reminded, one says who goes, and in the morning they set out by themselves.
static void theyMeetAtTheMark() {
    std::set<Type> kinds;
    for (uint64_t seed = 1; seed <= 24; ++seed) {
        const World w(seed);
        const Entity* mark = w.find(w.meeting().mark);
        CHECK(mark && isLandmark(mark->type) && !mark->owner && w.nextMeeting() == 3);
        if (!mark) continue;
        kinds.insert(mark->type);
        for (int p = 1; p <= 2; ++p) {
            CHECK(w.explored(p, tileOf(mark->pos)) && w.reachable(w.meeting().at, *first(w, Type::Hearth, p)));
            CHECK(!w.canPlace(p, Type::Hut, World::cornerFor(Type::Hut, w.meeting().at)) && !w.canPlace(p, Type::Campfire, World::cornerFor(Type::Campfire, w.meeting().at)));
        }
        CHECK(distance(mark->pos, w.meeting().at) < 5);
    }
    CHECK(kinds.size() == 3);

    int went = 0, later = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        World w(seed);
        Bot one(1, false), two(2, false);
        one.mingles = false;
        const Id mark = w.meeting().mark;
        const Vec2 at = w.meeting().at;
        std::map<int, int> reminded;                                // on which day, how often
        int refused = 0;
        const auto step = [&] {
            w.clearEvents(), one.think(w), two.think(w), w.tick();
            for (const Event& e : w.events()) if (e.kind == Event::Eve && e.player == 1) ++reminded[w.day()];
        };
        const auto say = [&](Command c) { c.kind = Command::Meet, c.player = 1; w.clearEvents(), w.apply(c); refused += std::count_if(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == Event::Denied; }) > 0; };
        say({});
        CHECK(refused == 1 && w.meeting().going.empty());           // two days before nobody knows yet
        while (w.day() < 5 || !w.soonMeeting()) step();
        CHECK(reminded[2] == 1 && reminded[5] == 1 && reminded.size() == 2 && w.soonMeeting() == 6);
        const std::vector<Id> all = w.unmarried(1);
        if (all.empty() || !w.willing(2)) continue;
        say({.units = {first(w, Type::Hearth, 1)->id}});
        CHECK(refused == 2 && w.meeting().going.empty());           // the hearth stays where it is
        say({});
        CHECK(w.meeting().going.size() == all.size() && w.meeting().said[1] == 6);
        say({.type = Type::Hearth});
        CHECK(w.meeting().going.empty() && w.meeting().said[1] == 6 && refused == 2);        // thought better of it
        say({.units = {all.front()}});
        CHECK(w.meeting().going == std::vector<Id>{all.front()});
        const std::optional<World> again = World::load(w.save());
        CHECK(again && again->checksum() == w.checksum() && again->meeting().going == w.meeting().going && again->meeting().mark == mark);
        while (w.day() < 6 || !w.meeting().on) {
            step();
            if (w.day() > 6) break;
            if (w.day() < 6 || w.dayTick() != kDayTicks * 30 / 100) continue;
            std::optional<World> sick = World::load(w.save());
            World& ill = *sick;                                     // the same morning, but they lie by the fire with a fever: nobody strikes them off, they go when it is over
            Entity* e = const_cast<Entity*>(ill.find(all.front()));
            if (!e || e->downed() || e->hp * 2 < def(e->type).hp) continue;
            e->sick = 700, e->task = Task::Rest;
            bool waited = false, late = false;
            for (int i = 0; i < 1500 && !late; ++i) {
                ill.clearEvents(), two.think(ill), ill.tick();
                for (const Goer& g : ill.meeting().goers) waited |= g.who == all.front() && g.how == Goer::Waits;
                late = std::any_of(ill.events().begin(), ill.events().end(), [&](const Event& v) { return v.kind == Event::SetOut && v.who == all.front(); });
            }
            CHECK(waited);
            later += late;
        }
        CHECK(w.meeting().on && w.meeting().mark == mark && w.meeting().at == at);
        for (const Id id : all) if (const Entity* e = w.find(id); e && w.meeting().on) {
            const bool goes = std::find(w.meeting().guests.begin(), w.meeting().guests.end(), id) != w.meeting().guests.end();
            CHECK(id == all.front() || !goes);                      // nobody but who was told
            went += goes && e->task == Task::Meet;
        }
        if (Entity* e = const_cast<Entity*>(w.find(all.front())); e && w.wentToMeet(1) && e->task == Task::Meet) {        // called back while they stand against a beast, they stay away
            e->task = Task::Hold;
            say({.type = Type::Hearth});
            CHECK(!w.wentToMeet(1));
            say({.units = {e->id}});
            CHECK(w.wentToMeet(1) && e->task == Task::Meet);
            for (int i = 0; i < 40; ++i) step();
            w.clearEvents();
            w.apply({.kind = Command::Move, .player = 1, .units = {e->id}, .at = e->pos});
            CHECK(!w.wentToMeet(1) && std::any_of(w.events().begin(), w.events().end(), [&](const Event& v) { return v.kind == Event::CalledOff && v.who == e->id; }));
            for (int i = 0; i < 100; ++i) step();
            CHECK(!w.wentToMeet(1));                                // an order counts: they do not slip away again
        }
    }
    std::printf("  %zu kinds of places, %d set out by themselves, %d of the ill as soon as they were well\n", kinds.size(), went, later);
    CHECK(later >= 3);
    CHECK(went >= 5);                                               // whoever is to go does not find somebody at home the evening before
}

// Orders at the edges of the rules: on the march, after an alarm, at the common fire, and twice in one breath.
static void ordersDoWhatTheySay() {
    {   // On the march a hunter puts out a fire as well as anybody.
        World w(2, Land::Crossing);
        Command c = order(1, Command::Pack, first(w, Type::Hearth, 1)->id);
        c.type = Type::Tree;
        w.apply(c);
        const Entity *g = first(w, Type::Gatherer, 1), *h = first(w, Type::Hunter, 1);
        CHECK(g && h);
        if (!g || !h) return;
        const Id hunter = h->id;
        c = order(1, Command::Build, g->id);
        c.type = Type::Campfire;
        for (int r = 2; r < 9 && !first(w, Type::Campfire, 1); ++r) c.at = c.to = g->pos + Vec2{Fixed(r), 0}, w.apply(c);
        for (int i = 0; i < 6000 && !(first(w, Type::Campfire, 1) && first(w, Type::Campfire, 1)->built()); ++i) { w.tick(); w.clearEvents(); }
        const Entity* fire = first(w, Type::Campfire, 1);
        CHECK(fire && fire->built());
        if (!fire) return;
        const Id was = fire->id;
        w.apply({.kind = Command::TakeDown, .player = 1, .units = {hunter}, .target = was});
        CHECK(w.find(hunter)->task == Task::Build && w.find(hunter)->target == was);
        for (int i = 0; i < 60 * kTicksPerSecond && w.find(was); ++i) { w.tick(); w.clearEvents(); }
        CHECK(!w.find(was));
    }
    {   // An alarm on the way: afterwards they go on to take it down.
        World w(3);
        const Id id = first(w, Type::Gatherer, 1)->id;
        const_cast<Player&>(w.player(1)).wood = 500, const_cast<Player&>(w.player(1)).stone = 500, const_cast<Player&>(w.player(1)).parts.hide = 50;
        Command c = order(1, Command::Build, id);
        c.type = Type::Stockpile;
        const Vec2 home = first(w, Type::Hearth, 1)->pos;
        Id site;
        for (int r = 4; r < 12 && !site; ++r) for (const Vec2 d : {Vec2{Fixed(r), 0}, Vec2{Fixed(-r), 0}, Vec2{0, Fixed(r)}}) if (!site) { c.at = c.to = home + d; w.apply(c); if (const Entity* b = w.find(w.find(id)->target); b && b->type == c.type) site = b->id; }
        for (int i = 0; i < 6000 && w.find(site) && !w.find(site)->built(); ++i) { w.tick(); w.clearEvents(); }
        CHECK(w.find(site) && w.find(site)->built());
        if (!w.find(site)) return;
        w.apply({.kind = Command::TakeDown, .player = 1, .units = {id}, .target = site});
        Entity& e = const_cast<Entity&>(*w.find(id));
        e.path.clear(), e.step = 0, e.task = Task::Hold, e.spell = w.now(), e.target = site;
        for (int i = 0; i < 20; ++i) { w.tick(); w.clearEvents(); }
        CHECK(w.find(id)->task == Task::Build && w.find(id)->target == site);
    }
    {   // Nobody attacks the fire at which the tribes meet.
        int tried = 0;
        for (uint64_t seed = 1; seed <= 6 && !tried; ++seed) {
            World w(seed);
            Bot one(1, false), two(2, false);
            while (w.day() < 4 && !w.find(w.meeting().fire)) { one.think(w), two.think(w), w.tick(), w.clearEvents(); }
            const Entity* fire = w.find(w.meeting().fire);
            const Entity* who = first(w, Type::Gatherer, 1, [&](const Entity& e) { return !e.downed() && !w.child(e) && !e.scared(w.now()); });
            if (!fire || !who) continue;
            ++tried;
            w.apply({.kind = Command::Target, .player = 1, .units = {who->id}, .target = fire->id});
            CHECK(who->task == Task::Move);
        }
        CHECK(tried > 0);
    }
    {   // Who leaves for the north is paid back once for what was begun, and does not eat two suppers.
        int left = 0;
        for (uint64_t seed = 1; seed <= 6 && !left; ++seed) {
            World w(seed, Land::Valley, true);
            Bot one(1, false), two(2, false);
            while (w.player(1).alive && (w.day() < 7 || w.dayTick() < kDayTicks * 78 / 100)) { one.think(w), two.think(w), w.tick(), w.clearEvents(); }
            Player& p = const_cast<Player&>(w.player(1));
            for (const Entity& e : w.entities()) if (e.owner == 1 && isHuman(e.type)) const_cast<Entity&>(e).sick = 0;
            p.wood += 200;
            if (w.canGo(1) != Deny::None) continue;
            ++left;
            Entity& hearth = const_cast<Entity&>(*w.campOf(1));
            hearth.queue = {{Type::Gatherer, Tech::Count, 0}};
            Command go = order(1, Command::North, hearth.id);
            go.type = Type::BerryBush;
            const int had = p.eats(), cost = def(Type::Gatherer).cost.food;
            w.apply(go);
            w.apply(go);
            CHECK(p.eats() == had + cost && hearth.queue.empty());
            p.food = p.berries = p.roots = p.nuts = p.dried = p.raw = p.parts.fat = 0;
            const int owed = p.owed, hungry = p.hungry;
            w.tick();
            CHECK(w.north() == 1 && w.player(1).owed == owed && w.player(1).hungry == hungry);
        }
        CHECK(left > 0);
    }
}

int main(int argc, char** argv) {
    if (argc > 2) onlySeed = std::strtoull(argv[2], nullptr, 10);
    const std::pair<const char*, void (*)()> tests[] = {
        {"fixed", fixedPoint},
        {"determinism", sameSeedSameWorld},
        {"trees", treesFallThenYieldWood},
        {"fishing", fishersStrikeAndSometimesMiss},
        {"hunting", huntingTurnsPreyIntoMeat},
        {"building", buildingCostsAndHouses},
        {"fallen", theFallenCanBeSavedOrMourned},
        {"fire", fireKeepsPeopleAlive},
        {"cooking", meatMustBeCooked}, {"snow", snowRemembersFeet}, {"wildfire", fireRunsThroughDryGrass},
        {"children", childrenGrowUpAndGrownUpsLearn},
        {"crowds", idlePeopleMakeWay}, {"facing", nobodyWalksBackwards},
        {"orders", [] { ordersFromTheWrongPlayerAreIgnored(); absurdOrdersAreHarmless(); ordersDoWhatTheySay(); }},
        {"ranges", everyRangeCanBeCrossed}, {"packing", aCampIsPackedUp}, {"falling", peopleFallAndFindTheirFeet}, {"journey", aJourneyEndsWell},
        {"replay", recordedMatchesReplay},
        {"silence", nothingHappensInSilence},
        {"lake", theLakeIsForEverybody},
        {"embers", firesAreMoved}, {"undoing", whatWasBuiltComesDown},
        {"yards", nobodyIsShutIn},
        {"passing", nobodyLeansForEver},
        {"walls", peopleNeverStandInWalls},
        {"thrive", tribesThriveOnEveryMap},
        {"loot", raidersCarryOffLoot},
        {"caves", cavesAreHomes},
        {"hides", nothingIsWasted},
        {"larder", theFoodYear},
        {"snares", snaresAreTended},
        {"fever", feverNeedsCare}, {"sleep", winterNightsAreSleptThrough}, {"winter", winterEatsWood}, {"cold", onlyAFireHelps}, {"wood", woodIsLife}, {"kin", familiesHold}, {"age", livesEndByTheFire}, {"cousins", cousinsDoNotMarry}, {"mark", theyMeetAtTheMark}, {"meeting", theyMarryOut}, {"sun", sunFollowsLatitude}, {"north", theNorthIsBare}, {"further", theTribeGoesNorth}, {"seals", sealsAreWaitedFor}, {"lamps", lampsBurnFat}, {"courage", bandsBreakAndRun}, {"beasts", beastsRespectARing}, {"alarm", childrenStayByTheFire}, {"tales", deedsAreTold}, {"gifts", giftsMakeFriends}, {"burial", theDeadAreBuried}, {"dying", dyingBesideAnEnemy},
        {"raids", raidsDecideMatches},
        {"saving", savedWorldsCarryOn},
    };
    for (const auto& [name, fn] : tests) {
        if (argc > 1 && std::string(argv[1]) != name) continue;
        std::printf("%s\n", name);
        fn();
    }
    std::printf(failures ? "%d check(s) failed\n" : "all good\n", failures);
    return failures ? 1 : 0;
}
