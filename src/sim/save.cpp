// Saved games: every field of the world, in order, as little-endian bytes.
// Adding a field to Entity, Player or World? Add it here too and raise kVersion.
#include <type_traits>
#include "sim/world.h"

namespace sim {
namespace {

constexpr uint32_t kMagic = 0x4C534E45, kVersion = 10;  // "ENSL"

uint64_t hash(std::span<const uint8_t> bytes) {
    uint64_t h = 1469598103934665603ULL;
    for (uint8_t b : bytes) h = (h ^ b) * 1099511628211ULL;
    return h;
}

template <class T> concept Number = std::is_integral_v<T> || std::is_enum_v<T>;

struct Writer {
    std::vector<uint8_t> bytes;
    static constexpr bool reading = false;
    template <Number T> void number(T& v) {
        const auto u = static_cast<uint64_t>(v);
        for (size_t i = 0; i < sizeof(T); ++i) bytes.push_back(static_cast<uint8_t>(u >> (8 * i)));
    }
};
struct Reader {
    std::span<const uint8_t> bytes;
    size_t at = 0;
    bool ok = true;
    static constexpr bool reading = true;
    template <Number T> void number(T& v) {
        if (bytes.size() - at < sizeof(T)) { ok = false; v = T{}; return; }
        uint64_t u = 0;
        for (size_t i = 0; i < sizeof(T); ++i) u |= uint64_t{bytes[at++]} << (8 * i);
        if constexpr (std::is_same_v<T, bool>) v = u != 0;
        else v = static_cast<T>(u);
    }
};

template <class A, Number T> void io(A& a, T& v) { a.number(v); }
template <class A> void io(A& a, Fixed& v) { io(a, v.raw); }
template <class A> void io(A& a, Vec2& v) { io(a, v.x); io(a, v.y); }
template <class A> void io(A& a, Id& v) { io(a, v.v); }
template <class A> void io(A& a, Job& v);
template <class A> void io(A& a, Parts& v);
template <class A> void io(A& a, Entity& v);
template <class A> void io(A& a, Projectile& v);
template <class A> void io(A& a, Player& v);
template <class A, class T, size_t N> void io(A& a, std::array<T, N>& v) { for (T& x : v) io(a, x); }
template <class A, class T, size_t N> void io(A& a, T (&v)[N]) { for (T& x : v) io(a, x); }
template <class A, class T> void io(A& a, std::optional<T>& v) {
    bool has = v.has_value();
    io(a, has);
    if constexpr (A::reading) { if (has) v.emplace(); else v.reset(); }
    if (has) io(a, *v);
}
template <class A, class T> void io(A& a, std::vector<T>& v) {
    auto n = static_cast<uint32_t>(v.size());
    io(a, n);
    if constexpr (A::reading) {
        if (n > a.bytes.size() - a.at) { a.ok = false; return; }  // every element takes at least a byte
        v.assign(n, T{});
    }
    for (T& x : v) io(a, x);
}
template <class A, class... T> void all(A& a, T&... v) { (io(a, v), ...); }

template <class A> void io(A& a, Parts& v) { all(a, v.hide, v.fur, v.bone, v.ivory); }
template <class A> void io(A& a, Job& v) { all(a, v.unit, v.tech, v.ticks); }
template <class A> void io(A& a, Projectile& v) { all(a, v.from, v.target, v.start, v.end, v.launched, v.lands, v.damage); }
template <class A> void io(A& a, Entity& e) {
    io(a, e.type);
    if (e.type == Type::None) return;  // a free slot is all defaults
    auto step = static_cast<uint32_t>(e.step);
    all(a, e.id, e.was, e.owner, e.pos, e.prev, e.facing, e.hp);
    all(a, e.task, e.target, e.goal, e.home, e.lastWork, e.aggressive, e.path, step, e.best, e.stuck, e.repath);
    all(a, e.work, e.workTick, e.lastStrikeHit, e.cooldown, e.cargoRes, e.cargoFrom, e.cargo, e.parts);
    all(a, e.name, e.warmth, e.sick, e.pushed, e.grownAt, e.downedAt, e.tended, e.falls);
    all(a, e.amount, e.fell, e.fellAt, e.fallDir, e.log);
    all(a, e.progress, e.queue, e.rally, e.fuel, e.born, e.seed);
    e.step = step;
}
template <class A> void io(A& a, Player& p) {
    all(a, p.food, p.wood, p.stone, p.parts, p.raw, p.pop, p.popCap, p.grief, p.fallen, p.births, p.owed, p.tech, p.alive, p.gathered, p.warned, p.warnedAt, p.hungry);
}

}  // namespace

template <class Archive> void World::archive(Archive& a) {
    all(a, rng_.state, now_, ents_, free_, generation_, occupant_, shots_, players_, sight_, region_);
}

std::vector<uint8_t> World::save() const {
    Writer w;
    uint32_t magic = kMagic, version = kVersion;
    uint64_t seed = seed_;
    all(w, magic, version, seed);
    const_cast<World*>(this)->archive(w);  // a Writer only looks
    uint64_t sum = hash(w.bytes);
    io(w, sum);
    return std::move(w.bytes);
}

std::optional<World> World::load(std::span<const uint8_t> bytes) {
    if (bytes.size() < 24) return {};
    Reader r{bytes.first(bytes.size() - 8)}, tail{bytes.last(8)};
    uint64_t sum = 0, seed = 0;
    uint32_t magic = 0, version = 0;
    io(tail, sum);
    if (sum != hash(r.bytes)) return {};
    all(r, magic, version, seed);
    if (magic != kMagic || version != kVersion) return {};
    std::optional<World> w(std::in_place, seed);  // the land itself grows from the seed again
    const size_t tiles = w->occupant_.size();
    w->archive(r);
    const bool whole = r.ok && r.at == r.bytes.size() && w->generation_.size() == w->ents_.size() &&
                       w->occupant_.size() == tiles && w->region_.size() == tiles && w->sight_[0].size() == tiles &&
                       w->sight_[1].size() == tiles && w->sight_[2].size() == tiles;
    if (!whole) return {};
    return w;
}

}  // namespace sim
