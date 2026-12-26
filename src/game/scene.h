// Turns the state of the simulation into things to draw: poses, falling trees, smoke, light.
// It only ever reads the World. All floating point and all randomness here is cosmetic.
#pragma once
#include <array>
#include <memory>
#include <vector>
#include "game/camera.h"
#include "game/frame.h"
#include "game/models.h"
#include "game/tongue.h"
#include "sim/world.h"

namespace game {

// The land of a tableau: one skin from the feet of the eye to the horizon, with its own trodden places and snow.
struct Stage {
    std::vector<StageVertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<uint8_t> paint;         // Map::N squared, rgba: r trodden, a snow
    uint32_t serial = 0;                // tells the renderer when it is another one
};

struct DrawList {
    std::array<std::vector<Instance>, static_cast<size_t>(M::Count)> meshes;
    std::vector<Particle> decals;       // on the ground, under everything that stands
    std::vector<Particle> particles;    // on top, soft
    std::vector<Person> people;
    FrameUniforms frame{};
    const Stage* stage = nullptr;       // a tableau instead of the valley, under this sky
    SkyUniforms sky{};
    void add(M m, const Instance& i) { meshes[static_cast<size_t>(m)].push_back(i); }
};

struct Canvas {                         // std140, mirrors shaders/canvas.frag: what a portrait is painted on
    glm::vec4 year;                     // x how green it is, y how far autumn has got, z how hard it storms, w how near a fire is
    glm::vec4 tribe;                    // rgb their pigment, w 1 where there is a wall behind them, 2 where they are in the water
    glm::vec4 land;                     // x where the ground is, y which piece of country, z how sharp it is, w 1 for a small one
};

// Somebody's portrait, painted beside the valley: see likeness.h.
struct Sitting {
    DrawList picture;
    Canvas canvas{};
    glm::ivec2 size{0};                 // pixels
    int cell = -1;                      // which of the little ones, -1 for the large one
    bool dug = false;                   // nothing to look at without the ground it lies in
};

struct Ghost {                          // building being placed
    sim::Type type = sim::Type::None;
    sim::Tile corner;
    bool allowed = false;
    std::vector<sim::Tile> tiles;       // of a fence, a ditch, an area ...
    std::vector<bool> fits;             // ... and for each of them whether it can be done there
    std::vector<sim::Tile> bank;        // ... and the side the earth of a ditch goes to
};

// Who somebody is follows from their number: nothing in the rules asks for it, but it shows and it sounds.
bool elder(const sim::Entity& e, bool child);
bool woman(const sim::Entity& e);

constexpr float kBigness = 1.42f;       // people are drawn larger than life, so that they read first

struct ViewState {                      // what the player is doing, for markers
    int player = 1;
    std::vector<sim::Id> selected;
    sim::Id hovered;
    bool overHole = false;              // over a hole in the sea ice, where somebody can wait for seals
    Ghost ghost;
    glm::vec3 orderAt{0};               // last right click
    float orderAge = 99;                // seconds since then
    bool orderHostile = false;
    Speech words;                        // what one of the chosen is saying
    float sat = 99;                     // portraits: seconds since they were chosen
    float awake = 1;                    // ... a small one that is about to hold still opens its eyes: 0 no blinking .. 1
    struct Portrait { float yaw = 0, pitch = 0, height = 0, lift = 0; } portrait;  // studio: a free camera, low and close, when height > 0
    int lineUpOnly = -1;                // ... and which one of them alone, 0..7
    int lineUpWork = 0;                 // ... at work: 1, 2 or 3 for the first, second and third eight acts
    int strip = -1;                     // ... or all of them the same person, at eight moments of one act; 100 more for running
    sim::Type load = sim::Type::None;   // ... with something to carry, from there
    float facing = 0;                   // ... turned this far away from the eye, radians
    int wardrobe = -1;                  // studio and stage: 0 hides for summer, 1 against the wind, 2 sewn, 3 coats of fur; -1 as the world has it
    int lineUp = 0;                     // studio: show a row of sample people, this number picks which
    sim::Id alone;                      // studio: a single thing on bare ground, as in a museum
    int model = -1;                     // ... or one shape out of models.h
    bool revealAll = false;             // draw as if there were no fog
};

class Scene {
public:
    Scene(const sim::World& w, const Models& m);
    ~Scene();
    void onEvents(const sim::World& w);                     // after every tick, before clearEvents()
    // alpha: 0..1 between the previous and the current tick. dt: real seconds since the last call.
    void build(const sim::World& w, const Camera& cam, const ViewState& view, float alpha, float dt, DrawList& out);

    float height(const sim::World& w, glm::vec2 p) const;   // ground height, or the water surface above it
    float level(const sim::World& w, glm::vec2 p) const;    // how high the land is around here, without its bumps: for the camera

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

glm::vec3 tribeColor(int player);       // 0 = nature

}  // namespace game
