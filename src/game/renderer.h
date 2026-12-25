// Draws a DrawList: shadow map, inked world, water, particles, bloom and grading, then the UI.
#pragma once
#include <memory>
#include <span>
#include <string>
#include "engine/gpu.h"
#include "engine/ui.h"
#include "game/scene.h"

namespace game {

class Renderer {
public:
    Renderer(engine::Gpu& gpu, const sim::World& w, const Models& models);
    ~Renderer();
    // Fog of war and trails, whenever they changed. reveal = show the whole map.
    void updateMaps(const sim::World& w, int player, bool reveal);
    // Renders one frame to the window, or to a picture of the given size when there is none.
    // `png`: also save the finished frame there. sittings: portraits to be painted anew before that; the others stay as they are.
    void draw(const DrawList& list, engine::Ui& ui, glm::uvec2 size, const std::string& png = {}, std::span<const Sitting> sittings = {});

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace game
