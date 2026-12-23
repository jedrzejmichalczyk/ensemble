// Placeholder. Replaced by the specialist for this subject.
#include "game/parts.h"
#include <glm/gtc/constants.hpp>

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

void sculptNature(Models& m) {
    for (M id : {M::PineCrown, M::BushLeaves}) {
        m.builder.color(0x8a6a48).blob({0, 0.3f, 0}, {0.25f, 0.3f, 0.25f}, 0.1f);
        m.range[static_cast<size_t>(id)] = m.builder.finish();
    }
}

namespace {
class Nature : public Part {
    bool owns(Type t) const override { return t == Type::Tree || t == Type::BerryBush || t == Type::Flint || t == Type::Shoal; }
    void draw(Ctx& c, const Entity& e, vec3 at, float yaw) override {
        c.out.add(static_cast<M>((e.type == Type::Tree ? M::PineCrown : M::BushLeaves)), instance(place(at, yaw), vec4(tribeColor(e.owner), 1)));
    }
};
}  // namespace
std::unique_ptr<Part> makeNature() { return std::make_unique<Nature>(); }
}  // namespace game
