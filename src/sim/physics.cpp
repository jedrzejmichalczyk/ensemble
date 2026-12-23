#include "sim/physics.h"
#include <algorithm>

namespace sim {
namespace {

constexpr int kSteps = 4;                               // per tick, so that nothing fast passes through something thin
constexpr Fixed kStep = Fixed::ratio(1, 20 * kSteps);   // seconds
constexpr Fixed kRolling = 0.13_fx;                     // resistance of the turf, as a share of the weight
constexpr Fixed kBounce = 0.32_fx;
constexpr Fixed kTopSpeed = 14;

}  // namespace

Vec3 normalAt(const Scenery& scene, Vec2 p) {
    constexpr Fixed d = 0.3_fx;
    const Fixed sx = (scene.height({p.x + d, p.y}) - scene.height({p.x - d, p.y})) / (d * 2);
    const Fixed sy = (scene.height({p.x, p.y + d}) - scene.height({p.x, p.y - d})) / (d * 2);
    return normalize(Vec3{-sx, -sy, 1});
}

Vec3 aim(Vec3 a, Vec3 b, Fixed pace) {
    const Vec2 d = b.flat() - a.flat();
    const Fixed t = max(length(d) / pace, 0.05_fx);
    return {d.x / t, d.y / t, (b.z - a.z) / t + kGravity * t / 2};
}

void topple(Hinge& h, Fixed length) {
    // A rod on a hinge: 3g/2L times the sine of its angle. Fibres hold on at first, boughs brake it later.
    for (int i = 0; i < kSteps; ++i) {
        h.swing += kGravity * 3 / (length * 2) * sin(min(h.lean, kHalfPi)) * 0.85_fx * kStep;
        h.swing -= h.swing * h.swing * 0.12_fx * kStep;
        h.lean += h.swing * kStep;
    }
}

Body& Physics::add(Body b) {
    b.serial = ++serials;
    b.was = b.at;
    bodies.push_back(b);
    return bodies.back();
}

Body* Physics::find(uint32_t serial) {
    for (Body& b : bodies) if (b.serial == serial) return &b;
    return nullptr;
}

void Physics::fly(Body& b, const Scenery& scene, std::vector<Knock>& knocks) {
    near_.clear();
    scene.around(b, length(b.speed) / 20 + 1, near_);
    for (int i = 0; i < kSteps; ++i) {
        b.speed.z -= kGravity * kStep;
        b.at += b.speed * kStep;
        const Fixed ground = scene.height(b.at.flat());
        const bool out = b.at.x < 0 || b.at.y < 0 || b.at.x >= scene.size() || b.at.y >= scene.size();
        const Obstacle* hit = nullptr;
        for (const Obstacle& o : near_)
            if (b.at.z < o.top && b.at.z > o.foot && distance(b.at.flat(), o.at) < o.radius) { hit = &o; break; }
        if (!hit && !out && b.at.z > ground) continue;
        knocks.push_back({b.serial, hit ? hit->tag : 0, length(b.speed), b.speed, b.at.flat()});
        if (!hit) b.at.z = max(b.at.z, ground);
        b.struck = hit ? hit->tag : 0;
        b.asleep = true;                                // the speed stays: it says which way it points
        return;
    }
}

void Physics::roll(Body& b, const Scenery& scene, std::vector<Knock>& knocks) {
    near_.clear();
    scene.around(b, b.radius + length(b.speed) / 20 + 1, near_);
    const Vec3 start = b.at;
    bool grounded = false;
    for (int i = 0; i < kSteps; ++i) {
        b.speed.z -= kGravity * kStep;
        b.at += b.speed * kStep;

        const Vec2 p = b.at.flat();
        const Fixed ground = scene.height(p);
        if (b.at.z - b.radius < ground + 0.02_fx) {
            const Vec3 n = normalAt(scene, p);
            const Fixed deep = (ground + b.radius - b.at.z) * n.z;
            if (deep > 0) b.at += n * deep;
            const Fixed into = -dot(b.speed, n);
            if (into > 0) {
                if (into > 1.6_fx) knocks.push_back({b.serial, 0, into, b.speed, p});
                b.speed += n * (into * (into > 1.6_fx ? Fixed(1) + kBounce : Fixed(1)));
            }
            // Rolling on: the turf holds it back a little. Of what pulls it downhill, some goes into the spin.
            const Fixed v = length(b.speed), hold = kGravity * n.z * kRolling * kStep;
            b.speed = v <= hold ? Vec3{} : b.speed * ((v - hold) / v);
            grounded = true;
        }
        if (ground < 0 && b.at.z < b.radius) {          // water takes the way off it
            b.speed = b.speed * (Fixed(1) - kStep * 5);
            b.wet = true;
        }
        for (const Obstacle& o : near_) {
            if (b.at.z - b.radius > o.top || b.at.z + b.radius < o.foot) continue;
            const Vec2 d = b.at.flat() - o.at;
            const Fixed reach = b.radius + o.radius, gap = length(d);
            if (gap >= reach) continue;
            const Vec2 n = gap.raw ? Vec2{d.x / gap, d.y / gap} : Vec2{1, 0};
            const Fixed closing = -dot(b.speed.flat() - o.speed, n);
            if (closing > 0) {
                const bool fresh = b.struck != o.tag || !b.again;
                if (fresh) knocks.push_back({b.serial, o.tag, closing, b.speed, b.at.flat()});
                b.struck = o.tag;
                b.again = 12;
                if (!fresh && o.mass.raw) continue;     // it has had its knock and is on its way
                // A light thing is brushed aside, a rooted one is not.
                const Fixed share = o.mass.raw ? o.mass / (o.mass + b.mass) : Fixed(1);
                const Vec2 back = n * (closing * share * (Fixed(1) + kBounce));
                b.speed.x += back.x;
                b.speed.y += back.y;
            }
            if (!o.mass.raw) {
                const Vec2 off = n * (reach - gap);
                b.at.x += off.x;
                b.at.y += off.y;
            }
        }
        const Fixed edge = scene.size() - b.radius;     // nothing leaves the valley
        if (b.at.x < b.radius || b.at.x > edge) { b.at.x = clamp(b.at.x, b.radius, edge); b.speed.x = -b.speed.x * kBounce; }
        if (b.at.y < b.radius || b.at.y > edge) { b.at.y = clamp(b.at.y, b.radius, edge); b.speed.y = -b.speed.y * kBounce; }
        if (const Fixed v = length(b.speed); v > kTopSpeed) b.speed = b.speed * (kTopSpeed / v);
    }
    b.still = grounded && length(b.at - start) < 0.012_fx ? b.still + 1 : 0;
    if (b.still > 8) { b.asleep = true; b.speed = {}; }
}

void Physics::tick(const Scenery& scene, std::vector<Knock>& knocks) {
    for (Body& b : bodies) {
        b.was = b.at;
        if (b.again > 0) --b.again;
        if (b.asleep) continue;
        if (b.kind == Body::Dart) fly(b, scene, knocks);
        else roll(b, scene, knocks);
    }
    // Rolling things among themselves.
    for (size_t i = 0; i < bodies.size(); ++i)
        for (size_t j = i + 1; j < bodies.size(); ++j) {
            Body &a = bodies[i], &b = bodies[j];
            if (a.kind != Body::Ball || b.kind != Body::Ball || (a.asleep && b.asleep)) continue;
            const Vec3 d = b.at - a.at;
            const Fixed reach = a.radius + b.radius;
            if (abs(d.x) >= reach || abs(d.y) >= reach || abs(d.z) >= reach) continue;
            const Fixed gap = length(d);
            if (gap >= reach) continue;
            const Vec3 n = gap.raw ? d * (Fixed(1) / gap) : Vec3{1, 0, 0};
            const Fixed whole = a.mass + b.mass, part = reach - gap;
            a.at -= n * (part * b.mass / whole);
            b.at += n * (part * a.mass / whole);
            const Fixed closing = dot(a.speed - b.speed, n);
            wake(a);
            wake(b);
            if (closing <= 0) continue;
            const Fixed push = closing * (Fixed(1) + kBounce) / whole;
            a.speed -= n * (push * b.mass);
            b.speed += n * (push * a.mass);
        }
}

}  // namespace sim
