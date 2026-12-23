// The scene is drawn by four specialists. Each owns the models, the animation and the
// lingering effects of its subject, and keeps whatever memory it needs between frames.
#pragma once
#include <functional>
#include <memory>
#include <vector>
#include "game/scene.h"

namespace game {

// Short-lived ink shapes: smoke, chips, leaves, splashes.
class Effects {
public:
    struct Spec {
        Particle look;
        glm::vec3 velocity{0};
        float gravity = 0;      // downwards, units/s^2
        float drag = 0;         // fraction of speed lost per second
        float life = 1;         // seconds
        float grow = 0;         // change of size per second
        float spin = 0;         // radians per second
        bool settle = false;    // stop at ground level instead of falling through
        float floorY = 0;
    };
    void spawn(const Spec& s);
    void update(float dt);
    void draw(std::vector<Particle>& out) const;
    static float random();      // 0..1
    static float random(float lo, float hi) { return lo + (hi - lo) * random(); }

private:
    struct Live { Spec s; float age = 0; };
    std::vector<Live> live_;
};

struct Ctx {                    // everything a specialist may need while drawing a frame
    const sim::World& w;
    const Camera& cam;
    const ViewState& view;
    DrawList& out;
    Effects& fx;
    float alpha;                // position between the previous tick (0) and the current one (1)
    float dt;                   // seconds since the last frame, 0 while paused
    float time;                 // seconds, for idle motion
    float night;                // 0..1
    float snow;                 // 0..1
    const std::vector<uint8_t>& wear;                       // trails: how trodden each tile is
    std::function<float(glm::vec2)> ground;                 // terrain height (below 0 under water)
    std::function<bool(glm::vec3, float)> onScreen;         // sphere test: position, radius
    std::function<bool(glm::vec2)> seen;                    // is this spot currently visible to the player?

    void light(glm::vec3 pos, float radius, glm::vec3 color) const {
        int n = static_cast<int>(out.frame.screen.w);
        if (n >= kMaxLights) return;
        out.frame.lightPos[n] = glm::vec4(pos, radius);
        out.frame.lightCol[n] = glm::vec4(color, 0);
        out.frame.screen.w = static_cast<float>(n + 1);
    }
};

class Part {
public:
    virtual ~Part() = default;
    virtual bool owns(sim::Type t) const = 0;
    virtual void onEvent(const sim::World&, const sim::Event&) {}
    virtual void begin(Ctx&) {}                             // once per frame, before the entities
    // `at` is interpolated and stands on the ground (or on the lake bed); yaw 0 faces +Z.
    virtual void draw(Ctx&, const sim::Entity&, glm::vec3 at, float yaw) = 0;
};

std::unique_ptr<Part> makePeople(const Models& m);     // people.cpp: gatherers, hunters, children, cairns, spears in flight
std::unique_ptr<Part> makeBeasts();     // beasts.cpp: animals and carcasses
std::unique_ptr<Part> makeNature();     // nature.cpp: trees, bushes, flint, fish, ground cover
std::unique_ptr<Part> makeCamp();       // camp.cpp: buildings, fire, smoke, building sites, snowfall

// --- transforms
glm::mat4 place(glm::vec3 at, float yaw, float scale = 1);
glm::mat4 segment(glm::vec3 from, glm::vec3 to, float thickness = 1, glm::vec3 front = {0, 0, 1});  // maps (0,0,0)-(0,1,0) onto from-to
glm::vec3 bend(glm::vec3 root, glm::vec3 tip, float upper, float lower, glm::vec3 pole);            // elbow or knee of a two-bone limb
inline glm::vec3 apply(const glm::mat4& m, glm::vec3 p) { return glm::vec3(m * glm::vec4(p, 1)); }
// How big a tree has grown, from its seed. Nature draws it; people aim their axes by it.
inline bool ancient(uint32_t seed) { return engine::hash01(seed + 57) < 0.05f; }      // one in twenty was old when the ice came
inline float treeSize(uint32_t seed) { return ancient(seed) ? 1.65f : 0.92f + 0.34f * engine::hash01(seed + 1); }   // girth
inline float treeTall(uint32_t seed) { return ancient(seed) ? 1.45f + 0.25f * engine::hash01(seed + 2) : 0.85f + 0.65f * engine::hash01(seed + 58); }
inline float smooth01(float t) { t = glm::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }

}  // namespace game
