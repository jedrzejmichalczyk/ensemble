// What animals do each tick.
#include <algorithm>
#include "sim/world.h"

namespace sim {

void World::tickAnimal(Entity& e) {
    if (falls(e)) return;
    if (e.type == Type::None || !isAnimal(e.type)) return;          // that was the end of it
    if (e.type == Type::Seal) return bask(e);
    if (struggle(e)) return;
    if (e.cooldown > 0) --e.cooldown;
    const uint32_t beat = now_ + (e.id.v & 0xFFFF);
    if (e.type == Type::Deer && e.task != Task::Flee && beat % 8 == 0) {
        for (uint16_t slot : actors_)
            if (const Entity& h = ents_[slot]; isHuman(h.type) && !h.within && distance(h.pos, e.pos) < 2.2_fx) {
                e.task = Task::Flee;
                e.work = Work::None;
                walkTo(e, bolt(e, normalize(e.pos - h.pos), rng_.between(3, 5)));
                break;
            }
    }
    const bool beast = e.type == Type::Wolf || e.type == Type::Lion || e.type == Type::Bear;
    const bool asleep = e.type == Type::Bear && winter() && e.task == Task::Idle;
    if (asleep) { e.work = Work::None; return; }
    if (beast && e.task == Task::Idle && e.cooldown == 0 && beat % 12 == 0) {
        Fixed best = e.type == Type::Bear || !dark() ? 4 : 8;
        for (uint16_t slot : actors_)
            if (const Entity& h = ents_[slot]; isHuman(h.type) && !h.downed() && !h.within && distance(h.pos, e.pos) < best && !firelit(h.pos) && reachable(e.pos, h.pos, gaitOf(e.type, 0))) {
                best = distance(h.pos, e.pos);
                e.target = h.id;
            }
        if (Entity* prey = get(e.target); prey && isHuman(prey->type) && best < (e.type == Type::Bear || !dark() ? 4 : 8)) stalk(e, *prey);
    }
    switch (e.task) {
        case Task::Menace: menace(e); break;
        case Task::Attack: {
            Entity* t = get(e.target);
            const bool leave = !t || t->type == Type::Carcass || t->downed() || t->within || distance(e.pos, e.home) > 17 || e.stuck > 60 ||
                               (beast && beat % 10 == 0 && firelit(e.pos));
            if (leave) {
                // Having brought somebody down, a predator is content to slink away for a while.
                const int rest = beast && t && t->downed() ? (e.type == Type::Wolf ? 50 : 120) * kTicksPerSecond : 0;
                idle(e);
                e.rushing = 0;
                e.cooldown = rest;
                e.task = Task::Flee;
                walkTo(e, e.home);
                break;
            }
            if (e.work == Work::Throw) {  // a lunge or a toss of the tusks
                if (++e.workTick == 8 && gap(e.pos, *t) < def(e.type).range + 0.6_fx) {
                    pounce(e, *t);
                    if (!isAnimal(e.type) || e.task != Task::Attack) break;
                }
                if (e.workTick >= 16) { e.work = Work::None; e.workTick = 0; }
                break;
            }
            if (!e.cooldown && e.rushing <= now_ && distance(e.pos, t->pos) > 3.5_fx) e.rushing = now_ + 4 * kTicksPerSecond;   // room for a charge
            const Fixed body = isAnimal(e.type) ? def(e.type).radius * 0.5_fx : 0_fx;
            if (approach(e, *t, def(e.type).range + body) && e.cooldown == 0) {
                e.work = Work::Throw;
                e.workTick = 0;
                e.cooldown = def(e.type).reload;
            }
            break;
        }
        case Task::Move:
        case Task::Flee:
            if (const bool there = follow(e); there || e.stuck > 20) {
                const Vec2 leap = e.leap;
                e.leap = {};
                idle(e);
                if (there && (leap.x.raw || leap.y.raw)) tumble(e, leap * def(e.type).speed);
            }
            break;
        default:
            e.work = Work::Eat;
            if (rng_.range(0, 150) == 0) {
                const Vec2 to = e.home + Vec2{rng_.between(-4, 4), rng_.between(-4, 4)};
                if (walkable(tileOf(to)) && !map_.water(tileOf(to)) && connected(e.pos, center(tileOf(to)), 0, 0, gaitOf(e.type, 0))) {
                    e.work = Work::None;
                    e.task = Task::Move;
                    walkTo(e, to);
                }
            }
            break;
    }
}

}  // namespace sim
