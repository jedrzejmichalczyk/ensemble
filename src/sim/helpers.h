// Small things several of the rule files need.
#pragma once
#include "sim/world.h"

namespace sim {

constexpr Fixed kBuildReach = 0.4_fx;

inline int& stockOf(Player& p, Res r) { return r == Res::Food ? p.food : r == Res::Wood ? p.wood : p.stone; }
constexpr Type signOf(Res r) { return r == Res::Food ? Type::BerryBush : r == Res::Wood ? Type::Tree : Type::Flint; }

inline void turnTo(Entity& e, Vec2 at) {
    const Vec2 d = at - e.pos;
    if (length(d) < 0.02_fx) return;
    e.facing = normalize(e.facing + normalize(d) * 0.35_fx);
}

// Stop walking.
inline void halt(Entity& e) {
    e.path.clear();
    e.step = 0;
}
// Drop what the hands are doing and turn to something else at once.
inline void begin(Entity& e, Task task, Id target) {
    e.work = Work::None;
    halt(e);
    e.target = target;
    e.task = task;
}

}  // namespace sim
