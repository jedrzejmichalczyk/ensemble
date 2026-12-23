// Placeholder. Replaced by the interface specialist.
#include "game/hud.h"

namespace game {
struct Hud::State {};
void Hud::onEvent(const SDL_Event& e, const sim::World&, const Scene&, Camera&) { if (e.type == SDL_EVENT_QUIT) quit = true; }
void Hud::onTick(const sim::World&) {}
void Hud::update(const sim::World&, const Scene&, Camera&, float) {}
void Hud::draw(engine::Ui& ui, const sim::World&, const Camera& cam) {
    ui.slab({20, 20}, {300, 60});
    ui.text("Ensemble żółw", {40, 60}, 30, {1, 1, 1, 1}, engine::Font::Title);
    ui.glyph(0, {240, 25}, 50, {0.7f, 0.2f, 0.1f, 1});
    ui.minimap(cam.screen - glm::vec2(180, 100), 160);
}
}  // namespace game
