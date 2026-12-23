// Placeholder. Replaced by the specialist for this subject.
#include "game/parts.h"
#include <glm/gtc/constants.hpp>

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

void sculptBeasts(Models& m) {
    for (M id : {M::DeerBody}) {
        m.builder.color(0x8a6a48).blob({0, 0.3f, 0}, {0.25f, 0.3f, 0.25f}, 0.1f);
        m.range[static_cast<size_t>(id)] = m.builder.finish();
    }
}

namespace {
class Beasts : public Part {
    bool owns(Type t) const override { return isAnimal(t) || t == Type::Carcass; }
    void draw(Ctx& c, const Entity& e, vec3 at, float yaw) override {
        c.out.add(static_cast<M>(M::DeerBody), instance(place(at, yaw), vec4(tribeColor(e.owner), 1)));
    }
};
}  // namespace
std::unique_ptr<Part> makeBeasts() { return std::make_unique<Beasts>(); }
}  // namespace game
