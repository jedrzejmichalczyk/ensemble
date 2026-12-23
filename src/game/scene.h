// Turns the state of the simulation into things to draw: poses, falling trees, smoke, light.
// It only ever reads the World. All floating point and all randomness here is cosmetic.
#pragma once
#include <array>
#include <memory>
#include <vector>
#include "game/camera.h"
#include "game/frame.h"
#include "game/models.h"
#include "sim/world.h"

namespace game {

struct DrawList {
    std::array<std::vector<Instance>, static_cast<size_t>(M::Count)> meshes;
    std::vector<Particle> decals;       // on the ground, under everything that stands
    std::vector<Particle> particles;    // on top, soft
    FrameUniforms frame{};
    void add(M m, const Instance& i) { meshes[static_cast<size_t>(m)].push_back(i); }
};

struct Ghost {                          // building being placed
    sim::Type type = sim::Type::None;
    sim::Tile corner;
    bool allowed = false;
};

struct ViewState {                      // what the player is doing, for markers
    int player = 1;
    std::vector<sim::Id> selected;
    sim::Id hovered;
    Ghost ghost;
    glm::vec3 orderAt{0};               // last right click
    float orderAge = 99;                // seconds since then
    bool orderHostile = false;
    bool revealAll = false;             // draw as if there were no fog
};

class Scene {
public:
    explicit Scene(const sim::World& w);
    ~Scene();
    void onEvents(const sim::World& w);                     // after every tick, before clearEvents()
    // alpha: 0..1 between the previous and the current tick. dt: real seconds since the last call.
    void build(const sim::World& w, const Camera& cam, const ViewState& view, float alpha, float dt, DrawList& out);

    float height(const sim::World& w, glm::vec2 p) const;   // ground height, or the water surface above it
    const std::vector<uint8_t>& wear() const;               // N*N bytes: trails trodden into the grass
    void restoreWear(const std::vector<uint8_t>& wear);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

glm::vec3 tribeColor(int player);       // 0 = nature

}  // namespace game
