// The skeleton under every person, the muscles that hang on it, and what puts both into a posture.
// A posture says where hands and feet are and how the trunk is held; the joints between are worked out here.
#pragma once
#include <array>
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <type_traits>

namespace game {

enum Bone : int {       // first those there is one of, then the paired ones: right, then left
    Pelvis, Belly, Chest, Neck, Head, JawBone, CapeTop, CapeTail, Apron,
    ClavR, ClavL,                       // collar bone and shoulder blade
    ArmR, ArmL, CrookR, CrookL,         // the upper arm: how it is swung, and near the elbow how it is turned as well
    ForeR, ForeL, WristR, WristL,       // the lower arm: near the elbow, and turned with the hand near the wrist
    HandR, HandL, KnuckleR, KnuckleL, FingerR, FingerL /* from the middle joint on */, ThumbR, ThumbL,
    ThighR, ThighL, ShinR, ShinL, FootR, FootL, ToeR, ToeL,
    LidR, LidL, BrowR, BrowL, LipR, LipL /* the corners of the mouth */, BoneCount
};
constexpr int kPaired = ClavR;          // from here on they come in pairs

enum class Build : int { Man, Woman, Child, Count };
enum Side { R = 0, L = 1 };             // facing +Z, the right hand is at -x

// Where the joints of a build are at rest. Whatever is sculpted is bound to them; the solver compares with this.
struct Rest {
    glm::vec3 hips{0, 0.50f, 0}, loins{0, 0.575f, -0.014f}, ribs{0, 0.665f, -0.016f}, neck{0, 0.903f, -0.004f}, skull{0, 0.955f, 0.004f}, jaw{0, 1.002f, 0.010f};
    glm::vec3 collar, shoulder, elbow, palm, hip, knee, ankle, heel, ball;      // the left ones
    glm::vec3 eye, brow, lip;
};
Rest restOf(Build b);
struct HandRest {               // the left hand: which way it reaches, across the knuckles, towards the palm; and where the fingers bend
    glm::vec3 along, across, inward, knuckle, middle, thumb;
    float size;
};
HandRest handOf(Build b);
constexpr float kKnuckleBend = 0.16f;                                                   // of a hand at rest
glm::mat4 boneFrame(glm::vec3 from, glm::vec3 y, glm::vec3 front, float length = 1);    // y along the bone, stretched to length
std::array<glm::mat4, BoneCount> restFrames(Build b);
glm::mat4 euler(float yaw, float pitch, float roll);                                    // turned, bent forwards, leant towards the right hand

// --- muscles. Each runs from one bone to another; when the bones bring its ends together it grows thick, when they pull it apart, thin.

enum class Muscle : int { Deltoid, Pec, Lat, Trap, Biceps, Triceps, Forearm, Glute, Quad, Ham, Calf, Flank, Breath, Gut, Count };
constexpr int kMuscles = static_cast<int>(Muscle::Count) * 2;     // number of a muscle: 2 * kind + side
struct Sinew {
    int from, to;               // bones of the left side
    glm::vec3 origin, insertion, belly;     // where it holds on at rest, and the middle of its thick part
    float reach;                // how far from the line between its ends the flesh still belongs to it
    float swell;                // how far its skin rises, at full strength
    float gain;                 // how much of that for every tenth it grows shorter; below 0 for those that run over a joint
};
Sinew sinewOf(Build b, Muscle m);

// --- posture

// Everything that can be said about how somebody holds themselves. Places are in the frame of the body, struck by somebody stocky and drawn
// out to their real height later (`tall`). Nothing but numbers, so that any two can be mixed, and one can be eased into the next.
struct Pose {
    glm::vec3 hips{0, 0.39f, 0};
    float lean = 0.06f, twist = 0, roll = 0;            // the ribs: forwards, turned, sideways. The loins follow halfway, the hips a third
    float tuck = 0, turn = 0, list = 0;                 // the hips, beyond that: tipped forwards, turned, one side down
    float nod = 0, look = 0, tilt = 0;                  // the head: down, turned, cocked
    glm::vec3 hand[2] = {{-0.17f, 0.36f, 0.04f}, {0.17f, 0.36f, 0.04f}};
    glm::vec3 foot[2] = {{-0.085f, 0.05f, 0}, {0.085f, 0.05f, 0}};     // the ankle, if the foot stood flat
    float heel[2] = {0, 0};                             // raised over the ball of the foot; below 0 the toes are up and it stands on the heel
    float toe[2] = {0.20f, 0.20f};                      // turned out
    float knee[2] = {0, 0};                             // the knee swung out
    float shrug[2] = {0, 0};                            // the shoulder lifted
    float elbow[2] = {0, 0};                            // swung out and up, 0 where it hangs by itself, 1 level with the hand
    float wrist[2] = {0, 0};                            // bent towards the palm, below 0 back
    glm::vec3 thumb[2] = {glm::vec3(0), glm::vec3(0)};  // which way the thumb side of the hand looks; 0 as it comes
    float curl[2] = {0.12f, 0.12f};                     // the fingers: -1 a flat hand, 0 at rest, 1 a fist
    glm::vec3 grip{0}, shaft{0, 1, 0}, edge{0, 0, 1};   // where the tool is held and how
    glm::vec3 root{0};                                  // the whole body stepped towards its work
    float effort = 0;                                   // how hard every muscle works, 0..1
    float breath = 0;                                   // -1 out .. 1 in
    // the face
    float jaw = 0, smile = 0, frown = 0, wonder = 0;    // mouth open, its corners up or down, brows drawn together, brows lifted
    float shut[2] = {0, 0};                             // the eyes: 0 open, 1 closed, a little below 0 wide with fright
    float gaze[2] = {0, 0};                             // where they look, aside and up, -1..1
};
constexpr size_t kChannels = sizeof(Pose) / sizeof(float);
static_assert(std::is_trivially_copyable_v<Pose> && sizeof(Pose) % sizeof(float) == 0);
Pose blendPose(const Pose& a, const Pose& b, float t);

struct Hung {                   // the skeleton in a posture
    std::array<glm::mat4, BoneCount> bone;          // in the frame of the body, true to size
    std::array<float, kMuscles> flex{};             // how far each muscle has swollen, about -1..1
    glm::vec3 palm[2];                              // where the hands really got to
};
struct Stature { Build build; float tall; bool armed; };      // whose body it is; how far postures are drawn out; whether a hand near the shaft holds it
Hung hang(const Pose& q, const Stature& who);

// Where a hand comes to when the arm hangs from the shoulder as it does in this posture, swung forwards and aside, bent at the elbow and
// turned in across the body. All in radians; the place is in the frame of the posture.
glm::vec3 dangle(const Pose& q, const Stature& who, int side, float ahead, float aside, float crook, float inward = 0);

// Two-bone limb: where the elbow or knee is.
glm::vec3 hinge(glm::vec3 root, glm::vec3 tip, float upper, float lower, glm::vec3 pole);

}  // namespace game
