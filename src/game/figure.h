// The human figure: anatomy, faces, hair, furs and clothes, sculpted once at the start and worn in combinations.
#pragma once
#include <array>
#include <glm/glm.hpp>
#include <vector>
#include "engine/mesh.h"
#include "engine/sculpt.h"
#include "game/skeleton.h"

namespace game {

enum class Stuff : int { Skin, Hair, Fur, Hide, Bone, Eye, Pigment, Plain, Count,       // up to here each has a dye of its own
                         Pelt = Count, Shag /* long hair on a beast */, Wet /* a nose, an eye */ };

enum class Wear : int {  // everything a figure can be put together from
    ManBody, WomanBody, ChildBody,
    FaceHawk, FaceBroad, FaceSharp, FaceSoft, FaceChild, FaceSage, FaceCrone,
    ManGarb, WomanGarb, ChildGarb,                  // hides, wrapped and tied
    ManShoes, WomanShoes, ChildShoes, ManBoots, WomanBoots, ChildBoots,
    ManLegs, WomanLegs, ChildLegs,                  // leggings
    ManShirt, WomanShirt, ChildShirt,               // cut and sewn
    ManCoat, WomanCoat, ChildCoat, Hood, Cowl,      // of fur, the hood up or down
    ManIvory, WomanIvory,                           // rows of beads sewn on the shirt
    Cape, Mantle, WolfHood, Teeth, Beads, Feathers,
    Mane, Topknot, Ropes, Braids, Loose, Mop,
    BeardLong, BeardShort,
    Deer, Antlers, Spikes /* what a doe carries */, Wolf, Lion, Bear, Mammoth, Seal,     // whole beasts, see creature.h
    Count
};

// The finest figures take most of the time it takes to start. They are worth it from this many pixels per tile.
constexpr float kPortraitPixels = 260;
enum class Fine : uint8_t { None, Heads, Busts /* what is seen of people in a portrait */, All };

struct Figures {
    std::vector<engine::SkinVertex> vertices;
    std::vector<uint32_t> indices;
    struct Level { engine::MeshRange range[static_cast<size_t>(Wear::Count)]; };
    static constexpr size_t kLevels = 3;
    Level levels[kLevels];                                  // for the usual distance, for leaning in, and for portraits
    std::vector<engine::SkinVertex> fuzz;                   // the single hairs over it all: see fuzz.h
    engine::MeshRange coat[static_cast<size_t>(Wear::Count)];
    std::array<glm::mat4, BoneCount> unrest[static_cast<size_t>(Build::Count)];     // inverse rest frames
};
Figures sculptFigures(Fine fine);

struct Person {                 // one figure to draw, on two legs or on four
    glm::vec4 bone[BoneCount * 3];
    glm::vec4 flex[(kMuscles + 3) / 4];     // how thick each muscle stands
    glm::vec4 params;           // x wind phase, y opacity, z old, w in a coat of fur
    glm::vec4 dye[static_cast<size_t>(Stuff::Count)];
    glm::vec4 look;             // x how the face is painted, y how the body is, z grime, w brightness
    glm::vec4 origin;           // where it stands; w = seed 0..1
    glm::vec4 face;             // xy where the eyes look, z how flushed the skin is
    uint64_t wears = 0;         // bits of Wear
    uint8_t level = 0;          // of detail
    void wear(Wear w) { wears |= 1ull << static_cast<int>(w); }
};
// Where something bound to this bone is now, given where it was sculpted.
inline glm::vec3 moved(const Person& p, int bone, glm::vec3 at) {
    const glm::vec4 v(at, 1);
    const auto b = static_cast<size_t>(bone) * 3;
    return {glm::dot(p.bone[b], v), glm::dot(p.bone[b + 1], v), glm::dot(p.bone[b + 2], v)};
}

}  // namespace game
