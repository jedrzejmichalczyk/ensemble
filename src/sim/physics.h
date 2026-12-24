// Things that move by themselves: gravity, slopes, rolling, bouncing, knocks. Exact to the last bit like everything
// in the simulation, and it knows nothing of tribes: whoever owns the world describes the surroundings (Scenery)
// and is told what bumped into what.
#pragma once
#include <vector>
#include "sim/fixed.h"

namespace sim {

constexpr Fixed kGravity = 7;           // tiles per second squared; a person is about 1.1 tiles tall

struct Body {
    enum Kind : uint8_t { Ball, Dart } kind = Ball;     // rolls and bounces; or flies point first and sticks
    uint32_t serial = 0;                // never reused
    uint32_t tag = 0;                   // the owner's: which of its things this body carries
    Vec3 at, was;                       // centre (the point of a dart), now and a tick ago
    Vec3 speed;                         // tiles per second
    Fixed radius, mass = 1;
    uint32_t from = 0, target = 0;      // the owner's: who threw it, and at whom
    int damage = 0;
    uint32_t struck = 0;                // the last thing it ran into ...
    int again = 0;                      // ... and the ticks before that may count once more
    int still = 0;                      // ticks without moving to speak of
    bool asleep = false;                // at rest until something wakes it
    bool wet = false;
    bool kept = false;                  // a spear worth picking up again
};

struct Obstacle {                       // an upright post
    uint32_t tag = 0;
    Vec2 at, speed;
    Fixed radius, foot, top;
    Fixed mass = 0;                     // 0: does not budge
};

struct Knock {
    uint32_t serial = 0;                // of the body
    uint32_t tag = 0;                   // of the obstacle, 0 for the ground
    Fixed speed;                        // how fast they came together
    Vec3 way;                           // where the body was going, tiles per second
    Vec2 at;
};

class Scenery {
public:
    virtual ~Scenery() = default;
    virtual Fixed height(Vec2 p) const = 0;                                         // of the ground or the lake bed; water stands at 0
    virtual void around(const Body& b, Fixed reach, std::vector<Obstacle>& out) const = 0;
    virtual Fixed size() const = 0;                                                 // the world is a square this wide
};

class Physics {
public:
    Body& add(Body b);                                                              // void after the next add
    Body* find(uint32_t serial);
    void wake(Body& b) { b.asleep = false; b.still = 0; }
    void remove(uint32_t serial) { std::erase_if(bodies, [&](const Body& b) { return b.serial == serial; }); }
    void tick(const Scenery& scene, std::vector<Knock>& knocks);                    // one twentieth of a second

    std::vector<Body> bodies;
    uint32_t serials = 0;

private:
    void roll(Body& b, const Scenery& scene, std::vector<Knock>& knocks);
    void fly(Body& b, const Scenery& scene, std::vector<Knock>& knocks);
    std::vector<Obstacle> near_;
};

// The ground's own upward direction at a point.
Vec3 normalAt(const Scenery& scene, Vec2 p);
// The throw that gets from `a` to `b` with this much sideways speed.
Vec3 aim(Vec3 a, Vec3 b, Fixed pace);

// A trunk swinging down about its foot. `lean` is the angle from upright.
struct Hinge { Fixed lean, swing; };
void topple(Hinge& h, Fixed length);

}  // namespace sim
