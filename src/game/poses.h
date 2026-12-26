// How people hold themselves: every kind of work, every way to stand, and the walk. Numbers only; the skeleton makes a body of them.
#pragma once
#include "game/skeleton.h"
#include "game/tongue.h"

namespace game {

constexpr float kTall = 1.22f;      // postures are struck in a stocky frame, then drawn out to a grown body's height

// What sets one person's walk apart from another's. 1 is how everybody does it.
struct Manner { float bounce = 1, sway = 1, swing = 1, lift = 1, toes = 0.14f, stoop = 0, wide = 0.055f; };
Manner mannerOf(uint32_t seed, Build b, bool old, bool hunter);

constexpr float kStride = 0.94f, kLope = 1.32f;         // how far one goes in a full cycle, walking and running, in heights of the body
// phase: 0 when the right heel comes down, 0.5 the left. run: 0 walks, 1 runs. limp: 0..1, on the left leg.
// Where they go, seen from the body: `way` is the direction in which the feet swing, x to the left and y ahead, `part` how long the steps are. Whoever
// goes backwards goes through the same steps from the end to the beginning, with `way` ahead and the phase running down.
struct Heading { glm::vec2 way{0, 1}; float part = 1; bool back = false; };
void gait(Pose& p, const Stature& who, float phase, float run, float limp, bool skips, const Manner& m, const Heading& to = {});

// Ways of standing about, none of them at attention.
constexpr int kIdles = 9, kArmed = 4;
Pose idle(const Stature& who, int way, float side, float t, float breathe);         // empty hands
Pose leaning(const Stature& who, int way, float t, float breathe);                  // with a spear: planted, leant on, over the shoulder, across the neck

// Work. u counts ticks within the stroke, which strikes at s and begins again at c.
Pose chopTree(float u, float s, float c, glm::vec3 hit);        // `hit` is where the blade must bite
Pose chopLog(float u, float s, float c, glm::vec3 hit);
Pose pickBerries(float u, float s, float c, float near);
Pose knap(float u, float s, float c);
Pose butcher(float u, float s, float c);
Pose fish(float u, float s, float c, glm::vec3 water, bool hit, float time);
Pose hammer(float u, float s, float c);
Pose delve(float u, float s, float c, glm::vec3 hit);           // with a digging stick
Pose heave(float u, float r);
Pose practise(float u);
Pose throwSpear(float u);
Pose tend(float u);
Pose offer(float t);
Pose thread(float t);
Pose dab(float t);

// Around the fire, and on the ground.
Pose tell(float t);
Pose dance(float t, float own);
Pose play(float t);
Pose warm(float t, bool cold);
Pose awe(float breathe);                // a tree comes down
Pose plant(float breathe);              // low behind the spear, its butt in the ground
Pose lying(float breathe);

// For tableaux.
Pose sit(float t, float own);
Pose gaze(float t, float own);
Pose raise(float t, float own);
Pose bow(float t, float own);
Pose point(float t);

// For portraits: the trunk a quarter turned away, the face towards whoever looks. What they have been through shows in it.
struct Mien {
    uint32_t seed;
    bool hunter, child, old, man;
    float sat, told;                    // seconds since they were chosen, and since they were last given an order
    float hurt;                         // 0..1
    bool hostile, asleep, down, sick, cold, grieving, afraid;
    bool talks = false;
    Mouth mouth{0, 0};                  // ... and what the lips are doing for it
};
constexpr float kQuarter = 0.52f;       // how far the trunk is turned
constexpr float kBeat = 5.5f, kCalm = 4.6f;            // seconds from one passing thought to the next, and when within them the face is at rest again
float beatOf(uint32_t seed);                            // how far into the first of them somebody is at time 0
Pose portray(const Stature& who, const Mien& m, float t, float breathe);

}  // namespace game
