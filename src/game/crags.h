// Rock where the land is too steep to walk: what the smooth height map becomes to the eye. Only the picture knows of it.
#pragma once
#include <glm/glm.hpp>
#include <vector>
#include "sim/map.h"

namespace game {

struct GroundVertex { glm::vec3 pos, normal; };

class Crags {
public:
    explicit Crags(const sim::Map& map);
    bool at(int x, int y) const;                                        // is this tile rock?
    void build(int x, int y, std::vector<GroundVertex>& out) const;     // the triangles of one such tile

private:
    static constexpr int kFine = 5;                                     // steps along the side of a tile
    static constexpr int kSide = sim::Map::N * kFine + 1;
    glm::vec3 shape(int gx, int gy) const;
    const glm::vec3& point(int gx, int gy) const;

    const sim::Map& map_;
    std::vector<float> depth_;                                          // per tile corner: 0 at the edge of the rock, 1 well inside
    std::vector<glm::vec3> points_;
};

}  // namespace game
