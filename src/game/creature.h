// The beasts of the cold steppe: anatomy, coats, horns and tusks, sculpted at the start like the people and drawn by the same shaders.
#pragma once
#include <array>
#include <glm/glm.hpp>
#include "game/figure.h"

namespace game {

enum class Beast : int { Deer, Wolf, Lion, Bear, Mammoth, Count };

namespace joint {
enum : int {            // paired: right, then left
    Loins, Breast, Throat, Crown, TailA, TailB,
    UpperHindR, UpperHindL, LowerHindR, LowerHindL, HindFootR, HindFootL,
    UpperForeR, UpperForeL, LowerForeR, LowerForeL, ForeFootR, ForeFootL,
    ToeA, ToeB, ToeC, ToeD /* nobody uses these: people have fingers there */, Jaw, Count,
    // A mammoth stands on pillars and never bares its teeth: those bones are in its trunk.
    TrunkA = HindFootR, TrunkB = HindFootL, TrunkC = ForeFootR, TrunkD = ForeFootL, TrunkE = Jaw
};
static_assert(static_cast<int>(Count) == static_cast<int>(BoneCount));
}  // namespace joint

// Where the joints are when the beast stands square, facing +z, its soles at y = 0; the left ones of each pair.
struct Anatomy {
    float scale;                        // tiles per unit of the sculpture
    glm::vec3 loins, withers, nape, poll, hinge;    // the spine from back to front, and the hinge of the jaw
    glm::vec3 eye, muzzle;
    std::array<glm::vec3, 3> tail;
    std::array<glm::vec3, 4> fore, hind;            // shoulder, elbow, wrist, sole; hip, stifle, hock, sole
    std::array<glm::vec3, 6> trunk{};
    bool pillars = false;
};
const Anatomy& anatomyOf(Beast b);

}  // namespace game
