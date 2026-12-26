// Saved games: every field of the world, each by its name.
// Adding a field to Entity, Player or World? Add it here too. Older games will have the value in it that a new one begins with; if that
// will not do, set it right in World::mend. Removing or moving a field or a value of an enum needs nothing. Renaming one needs a line in kRenamed.
#include <algorithm>
#include "sim/archive.h"

namespace sim {
namespace {

constexpr uint32_t kMagic = 0x57534E45;                               // "ENSW"
constexpr uint32_t kNameless = 0x4C534E45, kLastNameless = 28;        // "ENSL": until December 2026 a file only had a number, and every change of the rules a new one
constexpr std::span<const Renamed> kRenamed{};                        // {"Entity", "tired", "weary"}: what `Entity::weary` was called before

}  // namespace

struct Header {
    uint64_t seed = 0;
    Land kind{};
    int north = 0;
};

template <class A> void io(A& a, Header& v) { SAVED(a, v, v.seed, v.kind, v.north); }
template <class A> void io(A& a, Map::Hole& v) { SAVED(a, v, v.shore, v.sea); }
// The land goes along, or a better way of making land would be the end of every game. Without what people have dug: that is in the ground.
template <class A> void io(A& a, Map& v) {
    std::vector<int32_t> wild;
    for (const Fixed h : v.wild_) wild.push_back(static_cast<int32_t>(h.raw));
    SAVED(a, v, wild, v.solid_, v.forest, v.caves, v.holes, v.start, v.ways);
    if constexpr (A::reading) {
        v.wild_.clear();
        for (const int32_t h : wild) v.wild_.push_back(Fixed::fromRaw(h));
        v.height_ = v.wild_;
    }
}
template <class A> void io(A& a, Parts& v) { SAVED(a, v, v.hide, v.fur, v.bone, v.ivory, v.fat); }
template <class A> void io(A& a, Cost& v) { SAVED(a, v, v.food, v.wood, v.stone, v.parts); }
template <class A> void io(A& a, Job& v) { SAVED(a, v, v.unit, v.tech, v.ticks); }
template <class A> void io(A& a, Hinge& v) { SAVED(a, v, v.lean, v.swing); }
template <class A> void io(A& a, Body& v) {
    SAVED(a, v, v.kind, v.serial, v.tag, v.at, v.was, v.speed, v.radius, v.mass, v.from, v.target, v.damage, v.struck, v.again, v.still, v.asleep, v.wet, v.kept);
}
template <class A> void io(A& a, Entity& e) {
    auto step = static_cast<uint32_t>(e.step);
    SAVED(a, e, e.type,                                                 // comes first: see `slots`
        e.id, e.was, e.owner, e.pos, e.prev, e.facing, e.hp,
        e.task, e.target, e.goal, e.home, e.lastWork, e.aggressive, e.path, step, e.best, e.stuck, e.repath,
        e.work, e.workTick, e.lastStrikeHit, e.cooldown, e.cargoRes, e.cargoFrom, e.cargo, e.parts,
        e.name, e.life, e.old, e.missing, e.warmth, e.sick, e.pushed, e.grownAt, e.downedAt, e.tended, e.falls,
        e.within, e.bearer, e.upTill, e.wary, e.nerve, e.broke, e.darts, e.spell, e.rushing, e.heart, e.gift, e.rite, e.goods, e.trapped, e.rounds,
        e.tired, e.harm, e.airborne, e.high, e.rush, e.brink, e.leap,
        e.amount, e.fell, e.fellAt, e.landedAt, e.hinge, e.burnt, e.fallDir, e.log,
        e.progress, e.stood, e.undone, e.paid, e.queue, e.rally, e.fuel, e.born, e.seed);
    e.step = step;
}
template <class A> void io(A& a, Deed& v) { SAVED(a, v, v.kind, v.type, v.day, v.who, v.cause, v.told, v.painted); }
template <class A> void io(A& a, Moment& v) { SAVED(a, v, v.kind, v.type, v.day, v.who, v.cause, v.times); }
template <class A> void io(A& a, Life& v) { SAVED(a, v, v.name, v.day, v.gone, v.end, v.mother, v.father, v.mate, v.since, v.came, v.from, v.away, v.born, v.dies, v.story); }
template <class A> void io(A& a, Goer& v) { SAVED(a, v, v.who, v.owner, v.life, v.how); }
template <class A> void io(A& a, Meeting& v) { SAVED(a, v, v.day, v.on, v.mark, v.at, v.fire, v.guests, v.one, v.two, v.until, v.quiet, v.refused, v.couples, v.going, v.said, v.goers, v.pairs); }
template <class A> void io(A& a, Player& p) {
    SAVED(a, p, p.lives, p.deeds, p.teller, p.tale, p.taleEnds, p.called, p.beads, p.regard, p.friends, p.met, p.owes, p.giftOn,
        p.food, p.berries, p.roots, p.nuts, p.dried, p.spoiled, p.lean, p.wood, p.stone, p.parts, p.raw, p.pop, p.popCap, p.grief, p.unburied, p.fallen, p.births, p.took, p.owed, by<Tech>(p.tech), p.alive, by<Res>(p.gathered), p.warned, p.warnedAt, p.hungry, p.dark,
        p.marching, p.embers, p.bearers, p.farthest, p.there, p.arrived, p.leaving, p.saveFat);
}

template <class Archive> void World::archive(Archive& a) {
    SAVED(a, *this, gentle_, rng_.state, now_, came_, meeting_, seals_, slots(ents_), free_, generation_, occupant_, ground_.snow, ground_.worn, ground_.fire, ground_.ash, ground_.dug, burning_, wind_, physics_.bodies, physics_.serials, players_, sight_, by<Gait>(region_));
}
template <class A> void io(A& a, World& w) { w.archive(a); }

uint64_t World::checksum() const {
    Hasher h;
    const_cast<World*>(this)->archive(h);  // a Hasher only looks
    return h.sum;
}

std::vector<uint8_t> World::save() const {
    Writer w;
    Header h{seed_, map_.kind, map_.north};
    World& me = const_cast<World&>(*this);  // a Writer only looks
    io(w, h), io(w, me.map_), io(w, me);
    return sealed(kMagic, w);
}

std::optional<World> World::load(std::span<const uint8_t> bytes) {
    Header h;
    Map land;
    std::optional<Opened> file = opened(kMagic, bytes);
    if (file) {
        Reader r(file->rest, file->shapes, kRenamed);
        r.begin(h), r.begin(land);
        if (!r.ok || r.lost || h.north < 0 || h.north > kFarthest || !land.whole()) return {};
        land.kind = h.kind, land.north = h.north;
        World w(h.seed, std::move(land));
        r.begin(w);
        if (!r.atEnd() || !w.mend()) return {};
        return w;
    }
    // One without names. They are supplied here, but it has no land either: that has to grow from its seed again, just as it was.
    if (bytes.size() < 37) return {};
    const auto number = [&](size_t at, size_t width) { uint64_t u = 0; for (size_t i = 0; i < width; ++i) u |= uint64_t{bytes[at + i]} << (8 * i); return u; };
    const size_t end = bytes.size() - 8;
    if (number(0, 4) != kNameless || number(4, 4) != kLastNameless || number(end, 8) != hash(bytes.first(end))) return {};
    h = {number(8, 8), static_cast<Land>(number(16, 1)), static_cast<int>(number(17, 4))};
    if (h.kind > Land::Crossing || h.north < 0 || h.north > kFarthest) return {};
    land.generate(h.seed, h.kind, h.north, Map::Shape::Before);
    if (land.fingerprint() != number(21, 8)) return {};
    World w(h.seed, std::move(land));
    Reader r(bytes.subspan(29, end - 29), *Shapes::parse(kShapes28), kRenamed);
    r.begin(w);
    if (!r.atEnd() || !w.mend()) return {};
    return w;
}

// After reading: works out what follows from the rest, and puts right what an older game did not know. False if this can be no world.
bool World::mend() {
    const size_t tiles = occupant_.size();
    const auto covers = [&](const auto& layer) { return layer.size() == tiles; };
    if (ents_.empty() || generation_.size() != ents_.size() || tiles != static_cast<size_t>(Map::N) * Map::N || !covers(ground_.snow) || !covers(ground_.worn) || !covers(ground_.fire) || !covers(ground_.ash) ||
        ground_.dug.size() != tiles + 2 * Map::N + 1 || !std::all_of(burning_.begin(), burning_.end(), [&](uint16_t i) { return i < tiles; }) || !std::all_of(sight_.begin(), sight_.end(), covers) ||
        !std::all_of(occupant_.begin(), occupant_.end(), [&](uint16_t s) { return s < ents_.size(); }) || !std::all_of(free_.begin(), free_.end(), [&](uint32_t s) { return s < ents_.size(); })) return false;
    for (int y = 0; y <= Map::N; ++y)
        for (int x = 0; x <= Map::N; ++x)
            if (ground_.dug[static_cast<size_t>(y * (Map::N + 1) + x)]) survey(x, y);
    // What there is no word for any more has left an empty place, and somebody else may take it.
    std::vector<bool> known(ents_.size());
    for (const uint32_t s : free_) known[s] = true;
    for (uint32_t s = 1; s < ents_.size(); ++s)
        if (ents_[s].type == Type::None && !known[s]) {
            ents_[s] = Entity{};
            free_.push_back(s);
            std::replace(occupant_.begin(), occupant_.end(), static_cast<uint16_t>(s), uint16_t{0});
        }
    for (uint32_t s = 1; s < ents_.size(); ++s)
        if (ents_[s].type != Type::None && ents_[s].id.v != (generation_[s] << 16 | s)) return false;
    for (const Entity& e : ents_)
        if (isHuman(e.type) && (e.owner >= kPlayers || e.life >= static_cast<int>(players_[e.owner].lives.size()))) return false;
    // Nobody can go on making what has no name any more.
    for (Entity& e : ents_) std::erase_if(e.queue, [](const Job& j) { return j.unit == Type::None && j.tech == Tech::Count; });
    if (!std::all_of(region_.begin(), region_.end(), covers)) updateRegions();
    rollCall();                                                     // or whoever asks before the next tick hears that there is nobody
    return true;
}

}  // namespace sim
