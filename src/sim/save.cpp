// Saved games: every field of the world, in order, as little-endian bytes.
// Adding a field to Entity, Player or World? Add it here too and raise kVersion.
#include <algorithm>
#include "sim/archive.h"

namespace sim {
namespace {

constexpr uint32_t kMagic = 0x4C534E45, kVersion = 28;  // "ENSL"

}  // namespace

template <class A> void io(A& a, Parts& v) { all(a, v.hide, v.fur, v.bone, v.ivory, v.fat); }
template <class A> void io(A& a, Job& v) { all(a, v.unit, v.tech, v.ticks); }
template <class A> void io(A& a, Vec3& v) { all(a, v.x, v.y, v.z); }
template <class A> void io(A& a, Hinge& v) { all(a, v.lean, v.swing); }
template <class A> void io(A& a, Body& v) {
    all(a, v.kind, v.serial, v.tag, v.at, v.was, v.speed, v.radius, v.mass, v.from, v.target, v.damage, v.struck, v.again, v.still, v.asleep, v.wet, v.kept);
}
template <class A> void io(A& a, Entity& e) {
    io(a, e.type);
    if (e.type == Type::None) return;  // a free slot is all defaults
    auto step = static_cast<uint32_t>(e.step);
    all(a, e.id, e.was, e.owner, e.pos, e.prev, e.facing, e.hp);
    all(a, e.task, e.target, e.goal, e.home, e.lastWork, e.aggressive, e.path, step, e.best, e.stuck, e.repath);
    all(a, e.work, e.workTick, e.lastStrikeHit, e.cooldown, e.cargoRes, e.cargoFrom, e.cargo, e.parts);
    all(a, e.name, e.life, e.old, e.missing, e.warmth, e.sick, e.pushed, e.grownAt, e.downedAt, e.tended, e.falls);
    all(a, e.within, e.upTill, e.wary, e.nerve, e.broke, e.darts, e.spell, e.rushing, e.heart, e.gift, e.rite, e.goods, e.trapped, e.rounds);
    all(a, e.tired, e.harm, e.airborne, e.high, e.rush, e.brink, e.leap);
    all(a, e.amount, e.fell, e.fellAt, e.landedAt, e.hinge, e.burnt, e.fallDir, e.log);
    all(a, e.progress, e.queue, e.rally, e.fuel, e.born, e.seed);
    e.step = step;
}
template <class A> void io(A& a, Deed& v) { all(a, v.kind, v.type, v.day, v.who, v.cause, v.told, v.painted); }
template <class A> void io(A& a, Moment& v) { all(a, v.kind, v.type, v.day, v.who, v.cause, v.times); }
template <class A> void io(A& a, Life& v) { all(a, v.name, v.day, v.gone, v.end, v.mother, v.father, v.mate, v.since, v.came, v.from, v.away, v.born, v.dies, v.story); }
template <class A> void io(A& a, Meeting& v) { all(a, v.day, v.on, v.at, v.fire, v.guests, v.one, v.two, v.until, v.quiet, v.refused, v.couples); }
template <class A> void io(A& a, Player& p) {
    all(a, p.lives, p.deeds, p.teller, p.tale, p.taleEnds, p.called, p.beads, p.regard, p.friends, p.met, p.owes, p.giftOn);
    all(a, p.food, p.berries, p.roots, p.nuts, p.dried, p.spoiled, p.lean, p.wood, p.stone, p.parts, p.raw, p.pop, p.popCap, p.grief, p.unburied, p.fallen, p.births, p.took, p.owed, p.tech, p.alive, p.gathered, p.warned, p.warnedAt, p.hungry, p.dark);
    all(a, p.marching, p.embers, p.bearers, p.farthest, p.there, p.arrived, p.leaving, p.saveFat);
}

template <class Archive> void World::archive(Archive& a) {
    all(a, gentle_, rng_.state, now_, came_, meeting_, seals_, ents_, free_, generation_, occupant_, ground_.snow, ground_.worn, ground_.fire, ground_.ash, ground_.dug, burning_, wind_, physics_.bodies, physics_.serials, players_, sight_, region_);
}

uint64_t World::checksum() const {
    Hasher h;
    const_cast<World*>(this)->archive(h);  // a Hasher only looks
    return h.sum;
}

std::vector<uint8_t> World::save() const {
    Writer w;
    uint32_t magic = kMagic, version = kVersion;
    uint64_t seed = seed_, land = map_.fingerprint();
    Land kind = map_.kind;
    int north = map_.north;
    all(w, magic, version, seed, kind, north, land);
    const_cast<World*>(this)->archive(w);  // a Writer only looks
    uint64_t sum = hash(w.bytes);
    io(w, sum);
    return std::move(w.bytes);
}

std::optional<World> World::load(std::span<const uint8_t> bytes) {
    if (bytes.size() < 24) return {};
    Reader r{bytes.first(bytes.size() - 8)}, tail{bytes.last(8)};
    uint64_t sum = 0, seed = 0, land = 0;
    uint32_t magic = 0, version = 0;
    Land kind{};
    int north = 0;
    io(tail, sum);
    if (sum != hash(r.bytes)) return {};
    all(r, magic, version, seed, kind, north, land);
    if (magic != kMagic || version != kVersion || kind > Land::Crossing || north < 0 || north > kFarthest) return {};
    std::optional<World> w(std::in_place, seed, kind, false, north);  // the land itself grows from the seed again
    if (w->map_.fingerprint() != land) return {};          // the generator has changed: this would be another valley
    const size_t tiles = w->occupant_.size();
    w->archive(r);
    if (w->ground_.dug.size() != tiles + 2 * Map::N + 1) return {};
    for (int y = 0; y <= Map::N; ++y)
        for (int x = 0; x <= Map::N; ++x)
            if (w->ground_.dug[static_cast<size_t>(y * (Map::N + 1) + x)]) w->survey(x, y);
    const bool whole = r.ok && r.at == r.bytes.size() && w->generation_.size() == w->ents_.size() &&
                       w->occupant_.size() == tiles && w->ground_.snow.size() == tiles && w->ground_.worn.size() == tiles && w->ground_.fire.size() == tiles && w->ground_.ash.size() == tiles &&
                       std::all_of(w->burning_.begin(), w->burning_.end(), [&](uint16_t i) { return i < tiles; }) && std::all_of(w->region_.begin(), w->region_.end(), [&](const auto& of) { return of.size() == tiles; }) && w->sight_[0].size() == tiles &&
                       w->sight_[1].size() == tiles && w->sight_[2].size() == tiles;
    if (!whole) return {};
    return w;
}

}  // namespace sim
