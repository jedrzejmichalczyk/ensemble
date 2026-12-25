// Rock where the land is too steep to walk: what the smooth height map becomes to the eye. Only the picture knows of it, and nobody ever digs there.
#pragma once
#include <glm/glm.hpp>
#include <vector>
#include "sim/map.h"

namespace game {

struct GroundVertex {
    glm::vec3 pos, normal;
    float foot;                         // how much rock there is round about, 0..1: where it is a half the rock begins, in a softer line than that of the tiles
    float dug = 0;                      // how much earth people have heaped up here, or taken away: below 0
};

class Crags {
public:
    explicit Crags(const sim::Map& map);
    bool at(int x, int y) const;                                        // is this tile rock?
    float foot(int x, int y) const { return foot_[static_cast<size_t>(y * (sim::Map::N + 1) + x)]; }        // at the corner of a tile
    glm::vec3 smooth(int x, int y) const;                               // the normal of the wild land there
    void build(int x, int y, std::vector<GroundVertex>& out) const;     // the triangles of one such tile

private:
    static constexpr int kFine = 5;                                     // steps along the side of a tile
    static constexpr int kSide = sim::Map::N * kFine + 1;
    glm::vec3 shape(int gx, int gy) const;
    const glm::vec3& point(int gx, int gy) const;

    const sim::Map& map_;
    std::vector<float> depth_, foot_;                                   // per tile corner: 0 at the edge of the rock, 1 well inside; see GroundVertex
    std::vector<glm::vec3> points_;
};

}  // namespace game
