// Draws what people make of earth and stakes: pits and their covers, houses under turf, fences, palisades and gates. Part of the camp.
#pragma once
#include <unordered_map>
#include "game/parts.h"

namespace game {

class Earthworks {
public:
    static bool owns(sim::Type t);
    static float height(sim::Type t);
    void begin(const Ctx& c) { std::erase_if(doors_, [&](const auto& kv) { return c.time - kv.second.seen > 1; }); }
    void draw(Ctx& c, const sim::Entity& e, glm::vec3 at);
    static void ghost(Ctx& c, const Ghost& g);
    static void fall(Ctx& c, sim::Type type, glm::vec3 at, int owner, float since);     // what a broken one looks like, for a few seconds

private:
    struct Door { float open = 0, way = 1, seen = 0; };
    std::unordered_map<uint32_t, Door> doors_;
    float swing(Ctx& c, const sim::Entity& gate, glm::vec3 at, glm::vec3 across);
};

}  // namespace game
