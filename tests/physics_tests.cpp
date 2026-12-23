// The laws of motion, first by themselves on made-up ground, then in a real valley.
#include <cstdio>
#include <functional>
#include <string>
#include "sim/world.h"

using namespace sim;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)
static double f(Fixed v) { return static_cast<double>(v.raw) / Fixed::kOne; }

struct Made final : Scenery {
    std::function<Fixed(Vec2)> land = [](Vec2) { return 1_fx; };
    std::vector<Obstacle> posts;
    Fixed height(Vec2 p) const override { return land(p); }
    Fixed size() const override { return 128; }
    void around(const Body&, Fixed, std::vector<Obstacle>& out) const override { out = posts; }
};
static Body ball(Vec3 at, Vec3 speed = {}, Fixed radius = 0.5_fx, Fixed mass = 12) {
    Body b;
    b.at = at, b.speed = speed, b.radius = radius, b.mass = mass;
    return b;
}

static void trigonometry() {
    CHECK(abs(sin(kHalfPi) - 1) < 0.001_fx);
    CHECK(abs(sin(Fixed::ratio(1, 2)) - 0.4794_fx) < 0.001_fx);
    CHECK(abs(cos(Fixed::ratio(1, 2)) - 0.8776_fx) < 0.001_fx);
    CHECK(abs(sin(-kHalfPi) + 1) < 0.001_fx && abs(sin(kPi)) < 0.001_fx);
}

static void throwsLandWhereTheyAreAimed() {
    for (const Fixed far : {2_fx, 4.2_fx, 6_fx})
        for (const Fixed rise : {-3_fx, 0_fx, 1.5_fx}) {
            Made m;
            Physics p;
            const Vec3 from{40, 40, 2}, to{Fixed(40) + far, 41, Fixed(2) + rise};
            m.posts.push_back({7, to.flat(), {}, 0.3_fx, to.z - 0.4_fx, to.z + 0.4_fx, 0});
            m.land = [&](Vec2) { return min(from.z, to.z) - 1; };
            Body b;
            b.kind = Body::Dart, b.at = from, b.speed = aim(from, to, 8);
            p.add(b);
            std::vector<Knock> k;
            for (int i = 0; i < 60 && k.empty(); ++i) p.tick(m, k);
            CHECK(k.size() == 1 && k[0].tag == 7);
        }
}

static void stonesObeyTheSlope() {
    // Down a ramp and out onto the flat: it gathers way, loses it again, and comes to rest.
    Made m;
    m.land = [](Vec2 p) { return max(Fixed(6) - max(p.x - 20, 0) * 0.5_fx, 1); };
    Physics p;
    p.add(ball({{24, 64}, m.height({24, 64}) + 0.5_fx}));
    std::vector<Knock> k;
    Fixed top = 0, energy = 1000;
    int ticks = 0;
    for (; ticks < 3000 && !p.bodies[0].asleep; ++ticks) {
        p.tick(m, k);
        const Body& b = p.bodies[0];
        const Fixed e = dot(b.speed, b.speed) / 2 + kGravity * b.at.z;
        CHECK(e <= energy + 0.35_fx);  // nothing comes from nothing
        energy = min(energy, e);
        top = max(top, length(b.speed));
        CHECK(b.at.z - b.radius > m.height(b.at.flat()) - 0.12_fx);  // and nothing sinks into the ground
    }
    std::printf("  rolled %.1f tiles in %d ticks, %.1f tiles/s at most\n", f(p.bodies[0].at.x) - 24, ticks, f(top));
    CHECK(p.bodies[0].asleep && top > 3.5_fx && p.bodies[0].at.x > 32);
    CHECK(p.bodies[0].at.y == 64_fx);  // straight down, not aside
    // On the level it stays where it is.
    Physics q;
    q.add(ball({64, 64, 1.5_fx}));
    for (int i = 0; i < 100; ++i) q.tick(m, k);
    CHECK(q.bodies[0].asleep && distance(q.bodies[0].at.flat(), {64, 64}) < 0.02_fx);
}

static void knocksPassOnTheirForce() {
    Made m;
    Physics p;
    p.add(ball({40, 40, 1.5_fx}, {6, 0, 0}));
    p.add(ball({42, 40, 1.5_fx}));
    std::vector<Knock> k;
    for (int i = 0; i < 12; ++i) p.tick(m, k);
    CHECK(p.bodies[1].speed.x > p.bodies[0].speed.x && p.bodies[1].speed.x > 2_fx);
    // A heavy stone brushes a person aside and is stopped by a rock.
    for (const Fixed mass : {1_fx, 0_fx}) {
        Physics q;
        m.posts.clear();
        m.posts.push_back({3, {42, 40}, {}, 0.33_fx, 1, 2.1_fx, mass});
        q.add(ball({40, 40, 1.5_fx}, {5, 0, 0}));
        k.clear();
        for (int i = 0; i < 12; ++i) q.tick(m, k);
        const bool past = q.bodies[0].at.x > 42_fx;
        CHECK(past == (mass > 0));
        int met = 0;
        for (const Knock& n : k) met += n.tag == 3;
        CHECK(met == 1);
    }
}

// Two thousand stones thrown about a real valley: none leaves it, none sinks, and all come to rest.
static void everythingComesToRest() {
    Map land;
    land.generate(3);
    struct Valley final : Scenery {
        const Map& m;
        explicit Valley(const Map& map) : m(map) {}
        Fixed height(Vec2 p) const override { return m.height(p); }
        Fixed size() const override { return Map::N; }
        void around(const Body&, Fixed, std::vector<Obstacle>&) const override {}
    } valley(land);
    Rng rng(9);
    int awake = 0, longest = 0;
    for (int i = 0; i < 2000; ++i) {
        const Vec2 at{rng.between(2, 126), rng.between(2, 126)};
        Physics p;
        const Fixed r = rng.between(0.3_fx, 0.6_fx);
        p.add(ball({at, land.height(at) + r + rng.between(0, 3)}, {rng.between(-6, 6), rng.between(-6, 6), rng.between(-2, 5)}, r));
        std::vector<Knock> k;
        int t = 0;
        for (; t < 1600 && !p.bodies[0].asleep; ++t) p.tick(valley, k);
        const Body& b = p.bodies[0];
        awake += !b.asleep;
        longest = std::max(longest, t);
        CHECK(b.at.x > 0 && b.at.y > 0 && b.at.x < 128_fx && b.at.y < 128_fx);
        CHECK(b.at.z > land.height(b.at.flat()));
    }
    std::printf("  still moving after 80 s: %d; longest run %d ticks\n", awake, longest);
    CHECK(awake == 0);
}

static void trunksFallOnWhoCannotMove() {
    int crushed = 0, dodged = 0, felled = 0;
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        World w(seed);
        std::vector<Id> crew;
        for (const Entity& e : w.entities()) if (e.owner == 1 && isHuman(e.type)) crew.push_back(e.id);
        const Entity* tree = nullptr;
        const Vec2 home = w.find(crew[0])->pos;
        for (const Entity& e : w.entities()) if (e.type == Type::Tree && w.reachable(home, e) && (!tree || distance(e.pos, home) < distance(tree->pos, home))) tree = &e;
        const Id id = tree->id;
        w.apply({.kind = Command::Target, .player = 1, .units = {crew[0]}, .target = id});
        for (int i = 0; i < 1600 && w.find(id) && !w.find(id)->landedAt; ++i) {
            w.tick();
            if (w.find(id)->falling() && w.find(id)->fellAt == w.now()) ++felled;
            for (const Event& e : w.events()) if (e.kind == Event::Hit || e.kind == Event::Downed) crushed += e.cause == Cause::Trunk;
            w.clearEvents();
        }
        const Entity* t = w.find(id);
        CHECK(t && t->landedAt);
        if (!t || !t->landedAt) continue;
        const uint32_t took = t->landedAt - t->fellAt;
        CHECK(took > 15 && took < 90);
        ++dodged;
    }
    std::printf("  %d trees came down, %d people of the crew hurt\n", felled, crushed);
    CHECK(crushed == 0);  // a healthy cutter knows where to stand
}

static void bouldersGoOverTheEdge() {
    int pushed = 0, fell = 0, boulders = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        World w(seed);
        const Entity* who = nullptr;
        for (const Entity& e : w.entities()) { if (e.owner == 1 && isHuman(e.type) && !who) who = &e; boulders += e.type == Type::Boulder; }
        const Id me = who->id;
        const Entity* rock = nullptr;
        for (const Entity& e : w.entities()) if (e.type == Type::Boulder && (!rock || distance(e.pos, who->pos) < distance(rock->pos, who->pos))) rock = &e;
        if (!rock) continue;
        const Id stone = rock->id;
        const Fixed high = w.map().height(rock->pos);
        w.apply({.kind = Command::Target, .player = 1, .units = {me}, .target = stone});
        bool gone = false;
        for (int i = 0; i < 4000; ++i) {
            w.tick();
            for (const Event& e : w.events()) gone |= e.kind == Event::Heaved && e.target == stone;
            w.clearEvents();
            const Entity* e = w.find(me);
            if (!e || e->downed()) break;
        }
        pushed += gone;
        if (gone && high - w.map().height(w.find(stone)->pos) > 1_fx) ++fell;
    }
    std::printf("  %d boulders in 8 valleys; %d of 8 pushed, %d went over\n", boulders, pushed, fell);
    CHECK(boulders > 20 && pushed >= 4 && fell >= pushed - 1);
}

int main(int argc, char** argv) {
    const std::pair<const char*, void (*)()> tests[] = {
        {"trigonometry", trigonometry}, {"throws", throwsLandWhereTheyAreAimed}, {"slopes", stonesObeyTheSlope}, {"knocks", knocksPassOnTheirForce},
        {"rest", everythingComesToRest}, {"trunks", trunksFallOnWhoCannotMove}, {"boulders", bouldersGoOverTheEdge}};
    for (const auto& [name, fn] : tests) {
        if (argc > 1 && std::string(argv[1]) != name) continue;
        std::printf("%s\n", name);
        fn();
    }
    std::printf(failures ? "%d check(s) failed\n" : "all good\n", failures);
    return failures ? 1 : 0;
}
