// Small things several of the rule files need.
#pragma once
#include "sim/world.h"

namespace sim {

constexpr Vec2 kCompass[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {0.7071_fx, 0.7071_fx}, {-0.7071_fx, -0.7071_fx}, {0.7071_fx, -0.7071_fx}, {-0.7071_fx, 0.7071_fx}};

constexpr Fixed kBuildReach = 0.4_fx;

constexpr Type signOf(Res r) { return r == Res::Food ? Type::BerryBush : r == Res::Wood ? Type::Tree : Type::Flint; }

inline void turnTo(Entity& e, Vec2 at) {
    const Vec2 d = at - e.pos;
    if (length(d) < 0.02_fx) return;
    e.facing = normalize(e.facing + normalize(d) * 0.35_fx);
}

// The way one walks, one looks. Whoever has to go right about turns on the spot: added up, the two directions would all but cancel out, and they would go backwards for seconds.
inline void faceWay(Entity& e, Vec2 dir) {
    if (const Vec2 left{-e.facing.y, e.facing.x}; dot(e.facing, dir) < 0) e.facing = normalize(e.facing + left * (dot(left, dir) < 0 ? -1 : 1));
    else e.facing = normalize(e.facing + dir * 0.35_fx);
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
