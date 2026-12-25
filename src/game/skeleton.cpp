#include "game/skeleton.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace game {
using glm::vec2, glm::vec3, glm::vec4, glm::mat3, glm::mat4, glm::quat;

namespace {
mat4 at(vec3 p) { return glm::translate(mat4(1), p); }
vec3 apply(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }
vec3 turned(const mat4& m, vec3 v) { return vec3(m * vec4(v, 0)); }
float ease(float a, float b, float x) { return glm::smoothstep(a, b, x); }
vec3 unit(vec3 v, vec3 otherwise) { return glm::dot(v, v) > 1e-10f ? glm::normalize(v) : otherwise; }
// Turns v the way the shortest turn from a to b goes.
vec3 swing(vec3 a, vec3 b, vec3 v) {
    const vec3 axis = glm::cross(a, b);
    const float c = glm::dot(a, b), k = 1 / std::max(1 + c, 0.02f);
    return v * c + glm::cross(axis, v) + axis * glm::dot(axis, v) * k;
}
size_t one(int bone, int side) { return static_cast<size_t>(bone + side); }
}  // namespace

mat4 euler(float yaw, float pitch, float roll) {
    mat4 m = glm::rotate(mat4(1), yaw, vec3(0, 1, 0));
    m = glm::rotate(m, pitch, vec3(1, 0, 0));
    return glm::rotate(m, roll, vec3(0, 0, 1));
}

Rest restOf(Build b) {
    Rest r;
    const float x = b == Build::Man ? 0.160f : b == Build::Woman ? 0.128f : 0.112f;
    r.collar = {0.018f, 0.884f, 0.024f};
    r.shoulder = {x, 0.856f, -0.006f};
    r.elbow = {x + 0.064f, 0.686f, -0.014f};
    r.palm = {x + 0.124f, 0.496f, 0.022f};
    r.hip = {0.064f, 0.490f, 0.0f};
    r.knee = {0.082f, 0.278f, 0.010f};
    r.ankle = {0.088f, 0.070f, -0.008f};
    r.heel = r.ankle + vec3(0, -0.068f, -0.044f);
    r.ball = r.ankle + vec3(0.008f, -0.054f, 0.068f);
    r.eye = {0.0305f, 1.0310f, 0.0680f};
    r.brow = {0.0300f, 1.0530f, 0.0820f};
    r.lip = {b == Build::Child ? 0.0195f : 0.0250f, 0.9725f, 0.0830f};
    return r;
}

HandRest handOf(Build b) {
    const Rest r = restOf(b);
    HandRest h;
    h.size = b == Build::Man ? 1.26f : b == Build::Woman ? 1.04f : 1.02f;
    h.along = glm::normalize(r.palm - r.elbow);
    h.across = glm::normalize(vec3(0, 0, 1) - h.along * h.along.z);
    h.inward = glm::cross(h.along, h.across);
    h.knuckle = r.palm + (h.along * 0.003f - h.inward * 0.0205f) * h.size;
    h.middle = h.knuckle + (h.along * std::cos(kKnuckleBend) + h.inward * std::sin(kKnuckleBend)) * 0.0250f * h.size;
    h.thumb = r.palm + (h.along * -0.024f + h.inward * 0.009f + h.across * 0.026f) * h.size;
    return h;
}

mat4 boneFrame(vec3 from, vec3 y, vec3 front, float length) {
    y = glm::length(y) > 1e-5f ? glm::normalize(y) : vec3(0, 1, 0);
    vec3 z = front - y * glm::dot(front, y);
    if (glm::length(z) < 1e-3f) z = std::abs(y.z) < 0.9f ? vec3(0, 0, 1) - y * y.z : vec3(0, 1, 0) - y * y.y;
    z = glm::normalize(z);
    return mat4(vec4(glm::cross(y, z), 0), vec4(y * length, 0), vec4(z, 0), vec4(from, 1));
}

std::array<mat4, BoneCount> restFrames(Build b) {
    const Rest r = restOf(b);
    std::array<mat4, BoneCount> m;
    m.fill(mat4(1));
    m[Pelvis] = at(r.hips), m[Belly] = at(r.loins), m[Chest] = at(r.ribs);
    m[Neck] = at(r.neck - vec3(0, 0.03f, 0)), m[Head] = at(r.skull), m[JawBone] = at(r.jaw);
    m[Apron] = at({0, 0.545f, 0.09f}), m[CapeTop] = at({0, 0.87f, -0.06f}), m[CapeTail] = at({0, 0.58f, -0.13f});
    const vec3 front(0, 0, 1);
    const HandRest hand = handOf(b);
    for (int side = 0; side < 2; ++side) {
        const vec3 k(side ? 1 : -1, 1, 1);
        const vec3 S = r.shoulder * k, E = r.elbow * k, P = r.palm * k, H = r.hip * k, K = r.knee * k, A = r.ankle * k;
        m[one(ClavR, side)] = at(r.collar * k);
        m[one(ArmR, side)] = m[one(CrookR, side)] = boneFrame(S, E - S, front, glm::distance(S, E));
        m[one(ForeR, side)] = m[one(WristR, side)] = boneFrame(E, P - E, front, glm::distance(E, P));
        m[one(HandR, side)] = boneFrame(P, P - E, front);
        m[one(KnuckleR, side)] = boneFrame(hand.knuckle * k, P - E, front);
        m[one(FingerR, side)] = boneFrame(hand.middle * k, P - E, front);
        m[one(ThumbR, side)] = boneFrame(hand.thumb * k, P - E, front);
        m[one(ThighR, side)] = boneFrame(H, K - H, front, glm::distance(H, K));
        m[one(ShinR, side)] = boneFrame(K, A - K, front, glm::distance(K, A));
        m[one(FootR, side)] = at(A), m[one(ToeR, side)] = at(r.ball * k);
        m[one(LidR, side)] = at(r.eye * k), m[one(BrowR, side)] = at(r.brow * k), m[one(LipR, side)] = at(r.lip * k);
    }
    return m;
}

// --- muscles ---------------------------------------------------------------------------------

Sinew sinewOf(Build b, Muscle m) {
    const Rest r = restOf(b);
    const vec3 S = r.shoulder, E = r.elbow, P = r.palm, T = r.hip, K = r.knee, A = r.ankle, ua = E - S, th = K - T, sh = A - K, fore = glm::normalize(P - E);
    const float k = b == Build::Man ? 1.0f : b == Build::Woman ? 0.55f : 0.30f;
    switch (m) {
        case Muscle::Deltoid: return {ClavL, ArmL, S + vec3(0, 0.045f, 0), S + ua * 0.50f + vec3(0.012f, 0, 0), S + vec3(0.016f, -0.020f, 0), 0.058f, 0.013f * k, 1.0f};
        case Muscle::Pec: return {Chest, ArmL, {0.018f, 0.800f, 0.052f}, S + ua * 0.24f + vec3(-0.004f, 0, 0.014f), {S.x * 0.42f, 0.800f, 0.054f}, 0.044f, 0.013f * k, 1.0f};
        case Muscle::Lat: return {Chest, ArmL, {0.050f, 0.620f, -0.050f}, S + ua * 0.18f + vec3(-0.010f, 0, -0.014f), {S.x * 0.60f, 0.745f, -0.044f}, 0.050f, 0.011f * k, 0.8f};
        case Muscle::Trap: return {Neck, ClavL, {0.016f, 0.948f, -0.022f}, S + vec3(-0.026f, 0.024f, -0.010f), {S.x * 0.42f, 0.908f, -0.022f}, 0.036f, 0.015f * k, 1.4f};
        case Muscle::Biceps: return {ArmL, ForeL, S + ua * 0.10f + vec3(0, 0, 0.020f), E + fore * 0.045f + vec3(0, 0, 0.014f), S + ua * 0.60f + vec3(0, 0, 0.022f), 0.036f, 0.018f * k, 1.0f};
        case Muscle::Triceps: return {ArmL, ForeL, S + ua * 0.14f - vec3(0, 0, 0.022f), E - vec3(0, 0, 0.026f) - fore * 0.012f, S + ua * 0.52f - vec3(0, 0, 0.022f), 0.034f, 0.013f * k, 1.0f};
        case Muscle::Forearm: return {ForeL, ForeL, E - fore * 0.01f, E + fore * 0.13f, E + fore * 0.050f, 0.036f, 0.009f * k, 0};
        case Muscle::Glute: return {Pelvis, ThighL, {0.040f, 0.540f, -0.060f}, T + th * 0.36f - vec3(0, 0, 0.040f), {0.050f, 0.495f, -0.060f}, 0.052f, 0.012f * k, 0.8f};
        case Muscle::Quad: return {Pelvis, ShinL, {T.x, 0.500f, 0.050f}, K + vec3(0, -0.012f, 0.034f), T + th * 0.52f + vec3(0.006f, 0, 0.034f), 0.050f, 0.011f * k, -0.35f};
        case Muscle::Ham: return {Pelvis, ShinL, {T.x, 0.485f, -0.045f}, K + sh * 0.12f - vec3(0, 0, 0.030f), T + th * 0.52f - vec3(0, 0, 0.034f), 0.044f, 0.012f * k, 0.7f};
        case Muscle::Calf: return {ThighL, FootL, K + vec3(0, 0.030f, -0.024f), r.heel + vec3(0, 0.020f, 0), K + sh * 0.30f - vec3(0, 0, 0.024f), 0.038f, 0.013f * k, 2.2f};
        case Muscle::Flank: return {Chest, Pelvis, {S.x * 0.56f, 0.690f, 0.012f}, {0.080f, 0.535f, 0.012f}, {S.x * 0.50f, 0.605f, 0.016f}, 0.052f, 0.012f * k, 1.0f};
        case Muscle::Breath: return {Chest, Chest, {0.010f, 0.700f, 0.050f}, {S.x * 0.70f, 0.850f, 0.030f}, {S.x * 0.36f, 0.775f, 0.045f}, 0.110f, 0.0085f, 0};
        case Muscle::Gut: return {Belly, Belly, {0.004f, 0.545f, 0.055f}, {0.030f, 0.690f, 0.055f}, {0.020f, 0.615f, 0.060f}, 0.080f, 0.0075f, 0};
        case Muscle::Count: break;
    }
    return {};
}

// --- posture ---------------------------------------------------------------------------------

Pose blendPose(const Pose& a, const Pose& b, float t) {
    auto now = std::bit_cast<std::array<float, kChannels>>(a);
    const auto to = std::bit_cast<std::array<float, kChannels>>(b);
    for (size_t i = 0; i < kChannels; ++i) now[i] += (to[i] - now[i]) * t;
    return std::bit_cast<Pose>(now);
}

vec3 hinge(vec3 root, vec3 tip, float upper, float lower, vec3 pole) {
    const vec3 d = tip - root;
    const float far = glm::length(d), len = std::clamp(far, std::abs(upper - lower) + 1e-3f, (upper + lower) * 0.9992f);
    const vec3 dir = far < 1e-4f ? vec3(0, -1, 0) : d / far;
    const float a = (upper * upper - lower * lower + len * len) / (2 * len), h = std::sqrt(std::max(upper * upper - a * a, 0.0f));
    return root + dir * a + unit(pole - dir * glm::dot(pole, dir), vec3(0)) * h;
}

namespace {
const Rest& restingAt(Build b) {
    static const std::array<Rest, 3> rests{restOf(Build::Man), restOf(Build::Woman), restOf(Build::Child)};
    return rests[static_cast<size_t>(b)];
}
float legsOf(Build b) { return b == Build::Child ? 1.0f : 1.075f; }     // drawn out a little: grown people are half legs

// Feet and trunk: what the limbs hang on.
struct Core { mat4 pelvis, belly, chest, foot[2], toe[2]; vec3 ankle[2]; };
Core core(const Pose& q, const Stature& who) {
    const Rest& rest = restingAt(who.build);
    const float legs = legsOf(who.build);
    const auto up = [&](vec3 p) { return vec3(p.x, p.y * who.tall, p.z); };
    Core c;
    // The feet first: they are where the ground is. A raised heel turns about the ball, raised toes about the heel.
    for (int h = 0; h < 2; ++h) {
        const float x = h == R ? -1.0f : 1.0f, pitch = q.heel[h];
        const vec3 side(x, 1, 1), flat = up(q.foot[h]) + vec3(0, rest.ankle.y - 0.05f * who.tall, 0), pivot = ((pitch > 0 ? rest.ball : rest.heel) - rest.ankle) * side, ball = (rest.ball - rest.ankle) * side;
        const mat4 yaw = euler(x * q.toe[h], 0, 0), foot = euler(x * q.toe[h], pitch, 0);
        c.ankle[h] = flat + turned(yaw, pivot) - turned(foot, pivot);
        const float air = std::clamp((q.foot[h].y - 0.055f) * 14, 0.0f, 1.0f);
        c.foot[h] = at(c.ankle[h]) * foot;
        c.toe[h] = at(c.ankle[h] + turned(foot, ball)) * euler(x * q.toe[h], pitch > 0 ? pitch * glm::mix(0.04f, 0.62f, air) : pitch * 1.25f, 0);
    }
    // The trunk: hips and ribs are stiff, and the loins between share out what they disagree about.
    const mat4 pelvis = euler(q.twist * 0.34f + q.turn, q.lean * 0.32f + q.tuck, q.roll * 0.25f + q.list), ribs = euler(q.twist, q.lean, q.roll);
    const mat4 loins = glm::mat4_cast(glm::slerp(glm::quat_cast(pelvis), glm::quat_cast(ribs), 0.55f));
    vec3 hips = up(q.hips);
    // Stand as tall as the legs allow, but never quite with locked knees: the postures were struck by somebody with shorter ones.
    const float most = (glm::distance(rest.hip, rest.knee) + glm::distance(rest.knee, rest.ankle)) * legs * 0.9955f;
    float room = 0.035f + 0.40f * (legs - 1);
    for (int h = 0; h < 2; ++h) {
        const vec3 H = hips + turned(pelvis, rest.hip * vec3(h == R ? -1 : 1, 1, 1) - rest.hips);
        const float away = glm::length(vec2(H.x - c.ankle[h].x, H.z - c.ankle[h].z));
        const float free = std::sqrt(std::max(most * most - away * away, 0.0f)) + c.ankle[h].y - H.y, soft = 0.012f, d = std::max(soft - std::abs(room - free), 0.0f) / soft;
        room = std::min(room, free) - d * d * soft * 0.25f;
    }
    hips.y += room;
    c.pelvis = at(hips) * pelvis;
    c.belly = at(apply(c.pelvis, rest.loins - rest.hips)) * loins;
    c.chest = at(apply(c.belly, rest.ribs - rest.loins)) * ribs;
    return c;
}
}  // namespace

vec3 dangle(const Pose& q, const Stature& who, int h, float ahead, float aside, float crook, float inward) {
    const Rest& rest = restingAt(who.build);
    const Core c = core(q, who);
    const float x = h == R ? -1.0f : 1.0f;
    const vec3 upper(x * std::sin(aside), -std::cos(aside) * std::cos(ahead), std::cos(aside) * std::sin(ahead));
    vec3 front = unit(vec3(-x * std::sin(inward), 0, std::cos(inward)) - upper * glm::dot(upper, vec3(-x * std::sin(inward), 0, std::cos(inward))), {0, 0, 1});
    const vec3 lower = upper * std::cos(crook) + front * std::sin(crook);
    const vec3 p = apply(c.chest, rest.shoulder * vec3(x, 1, 1) - rest.ribs) + turned(c.chest, upper * glm::distance(rest.shoulder, rest.elbow) + lower * glm::distance(rest.elbow, rest.palm));
    return {p.x, p.y / who.tall, p.z};
}

Hung hang(const Pose& q, const Stature& who) {
    static const std::array<HandRest, 3> hands{handOf(Build::Man), handOf(Build::Woman), handOf(Build::Child)};
    static const auto unrests = [] {
        std::array<std::array<mat4, BoneCount>, 3> u;
        for (size_t b = 0; b < 3; ++b) { u[b] = restFrames(static_cast<Build>(b)); for (mat4& m : u[b]) m = glm::inverse(m); }
        return u;
    }();
    static const auto sinews = [] {
        std::array<std::array<Sinew, static_cast<size_t>(Muscle::Count)>, 3> s;
        for (size_t b = 0; b < 3; ++b) for (size_t m = 0; m < s[b].size(); ++m) s[b][m] = sinewOf(static_cast<Build>(b), static_cast<Muscle>(m));
        return s;
    }();
    const auto mine = static_cast<size_t>(who.build);
    const Rest& rest = restingAt(who.build);
    const HandRest& hand = hands[mine];
    const bool child = who.build == Build::Child, she = who.build == Build::Woman;
    const auto up = [&](vec3 p) { return vec3(p.x, p.y * who.tall, p.z); };
    const vec3 ahead(0, 0, 1);
    Hung out;
    auto& b = out.bone;
    b.fill(mat4(1));

    const Core c = core(q, who);
    const mat4 ribs = mat4(glm::mat3(c.chest)), pelvis = mat4(glm::mat3(c.pelvis));
    b[Pelvis] = c.pelvis, b[Belly] = c.belly, b[Chest] = c.chest;
    for (int h = 0; h < 2; ++h) b[one(FootR, h)] = c.foot[h], b[one(ToeR, h)] = c.toe[h];
    const vec3 nape = rest.neck - vec3(0, 0.03f, 0);
    const mat4 head = euler(q.twist * 0.35f + q.look, q.lean * 0.3f + q.nod, q.roll * 0.3f + q.tilt);
    b[Neck] = at(apply(b[Chest], nape - rest.ribs)) * glm::mat4_cast(glm::slerp(glm::quat_cast(ribs), glm::quat_cast(head), 0.48f));
    const float big = child ? 1.50f : she ? 1.13f : 1.15f;      // of the head: what one looks for first
    b[Head] = at(apply(b[Neck], rest.skull - nape)) * head * glm::scale(mat4(1), vec3(big));

    // --- the face
    const auto onHead = [&](vec3 p) { return b[Head] * at(p - rest.skull); };
    b[JawBone] = onHead(rest.jaw) * at({0, -0.004f * q.jaw, 0.003f * q.jaw}) * euler(0, 0.30f * q.jaw, 0);
    for (int h = 0; h < 2; ++h) {
        const float x = h == R ? -1.0f : 1.0f;
        const vec3 side(x, 1, 1);
        b[one(LidR, h)] = onHead(rest.eye * side) * euler(0, 0.80f * std::max(q.shut[h], -0.22f), 0);
        b[one(BrowR, h)] = onHead(rest.brow * side) * at(vec3(-x * 0.0040f * q.frown, 0.0085f * q.wonder - 0.0050f * q.frown, 0.0012f * q.frown)) * euler(0, 0, -x * (0.20f * q.wonder - 0.34f * q.frown) * 0.6f);
        b[one(LipR, h)] = onHead(rest.lip * side) * at(vec3(x * 0.0055f * std::max(q.smile, 0.0f), 0.0085f * q.smile - 0.0060f * q.jaw, -0.0035f * std::abs(q.smile) - 0.002f * q.jaw));
    }

    // --- arms. The shoulder comes along when a hand goes up, forwards or back.
    const vec3 shaft = unit(up(q.shaft), {0, 1, 0}), grip = up(q.grip), forward = turned(ribs, ahead);
    const mat4 unribs = glm::transpose(ribs);
    for (int h = 0; h < 2; ++h) {
        const float x = h == R ? -1.0f : 1.0f;
        const vec3 side(x, 1, 1);
        vec3 P = up(q.hand[h]);
        const float ua = glm::distance(rest.shoulder, rest.elbow) * 1.03f, fa = glm::distance(rest.elbow, rest.palm) * 1.03f, palmLong = 0.040f * hand.size;
        const vec3 hung = apply(b[Chest], rest.shoulder * side - rest.ribs), want = turned(unribs, P - hung);
        const vec3 way = unit(want, {0, -1, 0});
        const float reach = std::min(glm::length(want) / (ua + fa), 1.1f), lift = ease(-0.55f, 1.0f, way.y) * 0.52f + 0.10f * ease(0.92f, 1.08f, reach), fore = way.z * ease(0.25f, 1.0f, reach);
        b[one(ClavR, h)] = b[Chest] * at(rest.collar * side - rest.ribs) * euler(-x * (fore > 0 ? 0.34f : 0.26f) * fore, 0, x * (lift + q.shrug[h]));
        const vec3 S = apply(b[one(ClavR, h)], (rest.shoulder - rest.collar) * side);
        if (const float far = glm::distance(P, S), most = (ua + fa) * 1.05f; far > most) P = S + (P - S) * (most / far);     // nobody's arms grow
        // which way the elbow points: back and down beside the body, forwards and out when the hand is over the head
        const float high = ease(0.05f, 0.85f, way.y), wide = std::clamp(q.elbow[h], -1.0f, 1.0f);
        vec3 pole = glm::mix(vec3(x * 0.42f, -0.62f, -0.66f), vec3(x * 0.90f, -0.30f, 0.22f), high);
        pole = wide >= 0 ? glm::mix(pole, vec3(x * 1.0f, 0.25f, -0.18f), wide) : glm::mix(pole, vec3(-x * 0.25f, -0.90f, 0.10f), -wide);
        pole = turned(ribs, pole);
        vec3 E = hinge(S, P, ua, fa, pole), W = P;
        const auto crook = [&](vec3 to) { return unit(((S + to) * 0.5f - E) * 8.0f + forward * 0.30f, forward); };
        vec3 inner = crook(P), along = unit(P - E, {0, -1, 0});
        // the hand: how it is turned, and bent at the wrist
        const vec3 off = P - grip;
        const float holds = who.armed ? 1 - ease(0.050f, 0.140f, glm::length(off - shaft * glm::dot(off, shaft))) : 0.0f;
        vec3 thumb = glm::normalize(inner + forward * 0.4f) + q.thumb[h] * 2.0f, reachOut;
        thumb = unit(thumb - along * glm::dot(thumb, along), forward);
        const vec3 inward = glm::cross(along, thumb) * x;
        reachOut = glm::normalize(along * std::cos(q.wrist[h]) + inward * std::sin(q.wrist[h]));
        if (holds > 0) {
            const vec3 across = along - shaft * glm::dot(along, shaft);
            if (glm::length(across) > 0.02f) reachOut = unit(glm::mix(reachOut, glm::normalize(across), holds), along), thumb = unit(glm::mix(thumb, shaft, holds), shaft);
        }
        W = P - reachOut * palmLong;
        E = hinge(S, W, ua, fa - palmLong, pole);
        inner = crook(W);
        const vec3 lower = unit(W - E, along);
        const mat4 palm = boneFrame(P, reachOut, thumb);
        // The upper arm swings the shortest way from where it hangs: the shoulder does not wring. What it turns on top of that is seen near the elbow only.
        const mat4& clav = b[one(ClavR, h)];
        const vec3 before = turned(clav, glm::normalize((rest.elbow - rest.shoulder) * side)), now = unit(E - S, before);
        const vec3 swung = swing(before, now, turned(clav, ahead));
        const float upperNow = glm::distance(S, E), lowerNow = glm::distance(E, W) + palmLong;
        b[one(ArmR, h)] = boneFrame(S, now, unit(swung * 0.72f + inner * 0.28f, inner), upperNow);
        b[one(CrookR, h)] = boneFrame(S, now, inner, upperNow);
        b[one(ForeR, h)] = boneFrame(E, lower, inner, lowerNow);
        const vec3 turnedHand = vec3(palm[2]);
        const float same = glm::dot(turnedHand, inner);
        b[one(WristR, h)] = boneFrame(E, lower, unit(turnedHand + inner * (same < -0.5f ? 0.9f : 0.30f), inner), lowerNow);
        b[one(HandR, h)] = palm;
        out.palm[h] = P;
        // fingers
        const float curl = glm::mix(q.curl[h], 1.0f, holds), knuckles = curl > 0 ? 0.42f * curl : 0.26f * curl, beyond = 1.05f * curl;
        const mat4 unpalm = glm::inverse(boneFrame(rest.palm, hand.along, ahead));
        const vec3 knuckle = apply(unpalm, hand.knuckle) * side, middle = (apply(unpalm, hand.middle) - apply(unpalm, hand.knuckle)) * side, root = apply(unpalm, hand.thumb) * side;
        b[one(KnuckleR, h)] = palm * at(knuckle) * glm::rotate(mat4(1), -x * knuckles, ahead);
        b[one(FingerR, h)] = b[one(KnuckleR, h)] * at(middle) * glm::rotate(mat4(1), -x * beyond, ahead);
        b[one(ThumbR, h)] = palm * at(root) * glm::rotate(glm::rotate(mat4(1), -x * glm::mix(0.30f * std::max(curl, 0.0f), 0.55f, holds), ahead), x * (curl < 0 ? -0.35f * curl : -0.30f * curl), vec3(1, 0, 0));
    }

    // --- legs. Knees go where the feet point, and a little where the hips do.
    const float thigh = glm::distance(rest.hip, rest.knee) * legsOf(who.build), shin = glm::distance(rest.knee, rest.ankle) * legsOf(who.build), leg = thigh + shin;
    for (int h = 0; h < 2; ++h) {
        const float x = h == R ? -1.0f : 1.0f;
        const vec3 side(x, 1, 1), H = apply(b[Pelvis], rest.hip * side - rest.hips), A = c.ankle[h];
        const vec3 toes = turned(euler(x * q.toe[h], 0, 0), ahead), front = turned(pelvis, ahead);
        const vec3 pole = toes * 0.55f + front * 0.45f + vec3(x * (0.06f + q.knee[h]), 0.30f, 0);
        const float stretch = std::max(1.0f, std::min(glm::distance(H, A) / (leg * 0.9992f), 1.05f));
        const vec3 K = hinge(H, A, thigh * stretch, shin * stretch, pole);
        const vec3 knees = unit((K - (H + A) * 0.5f) * 8.0f + (toes + front) * 0.15f, front);
        b[one(ThighR, h)] = boneFrame(H, K - H, knees, glm::distance(H, K));
        b[one(ShinR, h)] = boneFrame(K, A - K, unit(knees + toes * 0.35f, knees), glm::distance(K, A));
    }

    // --- the muscles: how much nearer to each other their ends have come
    for (int side = 0; side < 2; ++side) {
        const vec3 mirror(side ? 1 : -1, 1, 1);
        const auto now = [&](int bone, vec3 p) { const auto k = static_cast<size_t>(bone >= kPaired ? bone - 1 + side : bone); return apply(b[k] * unrests[mine][k], p * mirror); };
        for (size_t m = 0; m < static_cast<size_t>(Muscle::Count); ++m) {
            const Sinew& s = sinews[mine][m];
            float k = 0;
            if (s.from != s.to) k = s.gain * (glm::distance(s.origin, s.insertion) / std::max(glm::distance(now(s.from, s.origin), now(s.to, s.insertion)), 1e-3f) - 1) * 2.4f;
            switch (static_cast<Muscle>(m)) {
                case Muscle::Breath: k = q.breath; break;
                case Muscle::Gut: k = -0.7f * q.breath; break;
                case Muscle::Forearm: k = 0.55f * std::max(q.curl[side], 0.0f) + 0.6f * q.effort; break;
                case Muscle::Flank: break;
                default: k += 0.40f * q.effort; break;
            }
            out.flex[m * 2 + static_cast<size_t>(side)] = std::clamp(k, -0.65f, 1.25f);
        }
    }
    return out;
}

}  // namespace game
