// The dead: carried home by daylight, laid in the ground near the fire with ochre, and with whatever the living can part with.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr int kNear = 46;                                            // so far people go for a body without being told
constexpr uint32_t kWaits = kDayTicks * 3 / 2;                       // after that there is nothing left to bury

}  // namespace

void World::entomb(Entity& g) {
    g.rite = players_[g.owner].marching || !campOf(g.owner) ? Rite::Cairn : Rite::Lying;   // on the way there is time for a few stones
}

Deny World::canLay(int p, const Entity& g, Type what) const {
    if (g.type != Type::Grave || g.owner != p || !g.unburied() || (g.rite == Rite::Open && g.progress >= kGraveDug)) return Deny::Late;
    if (g.goods & (what == Type::Hunter ? kWithSpear : kWithBeads)) return Deny::Enough;
    const Player& pl = player(p);
    return (what == Type::Hunter ? pl.canPay(kGraveSpear) : pl.beads > 0) ? Deny::None : Deny::Cost;
}

// Beside those who were buried before, else a few steps from the fire.
std::optional<Vec2> World::restingPlace(const Entity& g, const Entity& bearer) const {
    const Entity* camp = campOf(g.owner);
    if (!camp) return {};
    std::vector<Vec2> others;
    for (const Entity& o : ents_)
        if (o.type == Type::Grave && o.id != g.id && (o.rite == Rite::Buried || o.rite == Rite::Open || o.rite == Rite::Carried))
            others.push_back(o.rite == Rite::Carried ? o.home : o.pos);
    std::optional<Vec2> best;
    Fixed least = 1000;
    const Tile mid = tileOf(camp->pos);
    for (int y = -12; y <= 12; ++y)
        for (int x = -12; x <= 12; ++x) {
            const Tile t{mid.x + x, mid.y + y};
            const Vec2 at = center(t);
            const Fixed far = distance(at, camp->pos);
            if (!Map::inside(t) || far < 6 || far > 12) continue;
            bool open = true;
            for (int k = 0; k < 9 && open; ++k) {
                const Tile n{t.x + k % 3 - 1, t.y + k / 3 - 1};
                open = Map::inside(n) && walkable(n) && !map_.water(n);
            }
            if (!open) continue;
            Fixed score = abs(far - 8), kin = 1000;
            for (const Vec2 o : others) kin = std::min(kin, distance(at, o));
            if (kin < 1.7_fx) continue;
            if (kin < 20) score = kin * 2 + score * 0.3_fx;
            if (score < least && connected(bearer.pos, at, 0, 0.5_fx, peopleOf(bearer.owner))) { least = score; best = at; }
        }
    return best;
}

void World::burials() {
    if (now_ % 20) return;
    std::array<int, kPlayers> waiting{};
    std::array<bool, kPlayers> busy{};
    for (uint16_t s : actors_) if (const Entity& e = ents_[s]; e.type != Type::None && e.task == Task::Bury) busy[e.owner] = true;
    for (Entity& g : ents_) {
        if (g.type != Type::Grave || !g.unburied()) continue;
        Player& pl = players_[g.owner];
        const Entity* camp = campOf(g.owner);
        const bool held = std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type != Type::None && ents_[s].task == Task::Bury && ents_[s].target == g.id; });
        if (!held) {
            if (g.rite == Rite::Carried) { g.rite = Rite::Lying; g.prev = g.pos; }     // laid down in a hurry
            if (pl.marching || !camp) g.rite = Rite::Cairn;
            else if (now_ - g.born > kWaits) {
                g.rite = Rite::Left;
                if (g.goods & kWithBeads) ++pl.beads;
                if (g.goods & kWithSpear) { pl.wood += kGraveSpear.wood; pl.stone += kGraveSpear.stone; }
                g.goods = 0;
                pl.grief = std::min(pl.grief + kGriefTicks / 2, kGriefTicks * 3);
                emit({.kind = Event::Unburied, .player = g.owner, .at = g.pos, .target = g.id, .value = g.name});
            } else if (const Fixed far = distance(g.pos, camp->pos); !busy[g.owner] && !night() && far < kNear &&
                       dayTick() < kMealtime - 50 * kTicksPerSecond - far.floor() * 30 &&          // there and back before dark
                       std::none_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type != Type::None && distance(ents_[s].pos, g.pos) < 6 && (menaces(ents_[s], g.owner) || (isAnimal(ents_[s].type) && ents_[s].type != Type::Deer)); }))
                if (Entity* who = volunteer(g.owner, g, true)) {
                    who->task = Task::Bury;
                    who->target = g.id;
                    who->pushed = false;
                    busy[g.owner] = true;
                }
        }
        waiting[g.owner] += g.unburied();
    }
    for (size_t p = 1; p < kPlayers; ++p) players_[p].unburied = waiting[p];
}

void World::endRite(Entity& e) {
    const Type habit = e.lastWork;
    idle(e);
    e.lastWork = habit;
    if (habit != Type::None) e.task = Task::Gather;
}

void World::bury(Entity& e) {
    Entity* g = get(e.target);
    if (!g || g->type != Type::Grave || !g->unburied()) { endRite(e); return; }
    if (g->rite == Rite::Lying) {
        if (!approach(e, *g, 0.5_fx)) return;
        turnTo(e, g->pos);
        e.work = Work::Swing;
        if (++e.workTick < 3 * kTicksPerSecond) return;
        const std::optional<Vec2> place = restingPlace(*g, e);
        if (!place) { g->rite = Rite::Cairn; endRite(e); return; }   // no room anywhere: stones, where they fell
        halt(e);
        e.workTick = 0;
        e.work = Work::None;
        g->home = *place;
        g->rite = Rite::Carried;
        walkTo(e, *place);
    } else if (g->rite == Rite::Carried) {
        g->pos = e.pos;
        g->facing = e.facing;
        if (e.path.empty() && distance(e.pos, g->home) > 0.6_fx) walkTo(e, g->home);
        if (!follow(e)) return;
        g->rite = Rite::Open;
        g->pos = g->prev = g->home;
        g->facing = Vec2{0, 1};
        g->progress = 0;
        halt(e);
        summonMourners(*g, e);
    } else {
        const Vec2 side = g->pos + Vec2{-0.2_fx, -0.85_fx};
        if (e.work == Work::None && distance(e.pos, side) > 0.3_fx && e.stuck < 25 && walkable(tileOf(side))) {
            if (e.path.empty() || distance(e.goal, side) > 0.2_fx) walkTo(e, side);
            if (!follow(e)) return;
        } else if (e.work == Work::None && !approach(e, *g, 1.2_fx)) return;
        e.path.clear();
        e.stuck = 0;
        turnTo(e, g->pos);
        e.work = Work::Swing;
        ++e.workTick;
        if (winter() && g->progress < kGraveDug && now_ % 2) return;  // the ground is frozen
        if (g->progress == kGraveDug - 1) summonMourners(*g, e);      // whoever was busy before
        if (g->progress == kGraveDug && ++g->amount < 14 * kTicksPerSecond &&      // wait for those on their way
            std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { const Entity& m = ents_[s]; return m.type != Type::None && m.task == Task::Mourn && m.target == g->id && !m.path.empty(); })) return;
        if (++g->progress >= kGraveClosed) { lay(e, *g); endRite(e); }
    }
}

// Whoever is near and can leave their work comes and stands by, children too. Their own people come first, and from far away.
void World::summonMourners(const Entity& g, const Entity& bearer) {
    int come = 0;
    for (uint16_t s : actors_) come += ents_[s].type != Type::None && ents_[s].task == Task::Mourn && ents_[s].target == g.id;
    for (const bool own : {true, false}) for (uint16_t s : actors_) {
        Entity& e = ents_[s];
        if (come >= (own ? 8 : 6)) break;
        if (!isHuman(e.type) || akin(e, g) != own) continue;
        if (e.owner != g.owner || !isHuman(e.type) || e.id == bearer.id || e.sick || e.downed() || e.within || e.scared(now_) || e.wary > now_) continue;
        if (e.task != Task::Idle && !(e.task == Task::Gather && !e.cargo)) continue;
        if (distance(e.pos, g.pos) > (own ? 45 : 20) || !connected(e.pos, g.pos, 0, 1.5_fx, peopleOf(e.owner))) continue;
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.task = Task::Mourn;
        e.target = g.id;
        // Shoulder to shoulder on the far side, so that the grave is seen.
        const Fixed angle = 3.93_fx + Fixed((come + 1) / 2 * (come % 2 ? 1 : -1)) * 0.45_fx;
        const Vec2 spot = g.pos + Vec2{sin(angle), cos(angle)} * 2;
        e.home = walkable(tileOf(spot)) ? spot : g.pos + Vec2{1.3_fx, 0};
        walkTo(e, e.home);
        ++come;
    }
}

void World::standBy(Entity& e) {
    const Entity* g = get(e.target);
    if (!g || g->type != Type::Grave || g->rite != Rite::Open) { endRite(e); return; }
    if (!e.path.empty() && e.stuck < 30 && !follow(e)) return;
    halt(e);
    e.stuck = 0;
    turnTo(e, g->pos);
}

void World::lay(const Entity& bearer, Entity& g) {
    Player& pl = players_[g.owner];
    g.rite = Rite::Buried;
    const int gifts = (g.goods & kWithBeads ? 1 : 0) + (g.goods & kWithSpear ? 1 : 0);
    pl.grief = std::max(0, pl.grief - kGriefTicks / 2 - gifts * kGriefTicks / 3);
    for (uint16_t s : actors_)                                       // whoever has said goodbye carries less
        if (Entity& e = ents_[s]; e.type != Type::None && akin(e, g) && (e.id == bearer.id || (e.task == Task::Mourn && e.target == g.id))) e.missing = std::min(e.missing, now_ + kMissing / 4);
    if (gifts)                                                       // they have seen that nobody here is forgotten
        for (uint16_t s : actors_)
            if (Entity& e = ents_[s]; e.type != Type::None && e.owner == g.owner && (e.id == bearer.id || (e.task == Task::Mourn && e.target == g.id))) e.heart = now_ + kDayTicks;
    emit({.kind = Event::Buried, .player = g.owner, .at = g.pos, .who = bearer.id, .target = g.id, .value = g.name});
    if (gifts) keep(g.owner, {.kind = Deed::Buried, .who = g.name}, 6);
}

}  // namespace sim
