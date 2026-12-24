// The human figure: anatomy, faces, hair, furs and clothes, sculpted once at the start and worn in combinations.
#pragma once
#include <array>
#include <glm/glm.hpp>
#include <vector>
#include "engine/mesh.h"
#include "engine/sculpt.h"

namespace game {

enum Bone : int {       // paired bones: right, then left
    Pelvis, Chest, Neck, Head, CapeTop, CapeTail,
    ArmR, ArmL, ForeR, ForeL, HandR, HandL, ThighR, ThighL, ShinR, ShinL, FootR, FootL,
    KnuckleR, KnuckleL, FingerR, FingerL /* from the middle joint on */, Apron, BoneCount
};
enum class Build : int { Man, Woman, Child, Count };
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
    Deer, Antlers, Spikes /* what a doe carries */, Wolf, Lion, Bear, Mammoth,     // whole beasts, see creature.h
    Count
};

// Where the joints of a build are at rest. The animator moves bones by comparing with this.
struct Rest {
    glm::vec3 hips{0, 0.50f, 0}, neck{0, 0.903f, -0.004f}, skull{0, 0.955f, 0.004f};
    glm::vec3 shoulder, elbow, palm, hip, knee, ankle;     // the left ones
};
Rest restOf(Build b);
struct HandRest {               // the left hand: which way it reaches, across the knuckles, towards the palm; and where the fingers bend
    glm::vec3 along, across, inward, knuckle, middle;
    float size;
};
HandRest handOf(Build b);
glm::mat4 boneFrame(glm::vec3 from, glm::vec3 y, glm::vec3 front, float length = 1);   // y along the bone, stretched to length
std::array<glm::mat4, BoneCount> restFrames(Build b);

// The figures for portraits take most of the time it takes to start. They are worth it from this many pixels per tile.
constexpr float kPortraitPixels = 260;

struct Figures {
    std::vector<engine::SkinVertex> vertices;
    std::vector<uint32_t> indices;
    struct Level { engine::MeshRange range[static_cast<size_t>(Wear::Count)]; };
    static constexpr size_t kLevels = 3;
    Level levels[kLevels];                                  // for the usual distance, for leaning in, and for portraits
    std::array<glm::mat4, BoneCount> unrest[static_cast<size_t>(Build::Count)];     // inverse rest frames
};
Figures sculptFigures(bool portraits);

struct Person {                 // one figure to draw, on two legs or on four
    glm::vec4 bone[BoneCount * 3];
    glm::vec4 params;           // x wind phase, y opacity
    glm::vec4 dye[static_cast<size_t>(Stuff::Count)];
    glm::vec4 look;             // x how the face is painted, y how the body is, z grime, w brightness
    glm::vec4 origin;           // where it stands; w = seed 0..1
    uint64_t wears = 0;         // bits of Wear
    uint8_t level = 0;          // of detail
    void wear(Wear w) { wears |= 1ull << static_cast<int>(w); }
};

}  // namespace game
