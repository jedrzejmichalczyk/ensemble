// Every shape in the game. Units: 1 = one map tile. Y is up. Animals and tools face +Z.
#pragma once
#include <array>
#include "engine/mesh.h"
#include "game/figure.h"

namespace game {

enum class M : int {
    // People themselves are in figure.h.
    // --- things people hold: the grip is at the origin, the business end along +Y
    Axe,            // total 0.55, stone blade at the top pointing towards +Z
    Spear,          // from y=-0.55 to y=0.75, flint tip at the top
    Hammerstone, Basket /* origin at the handle, hangs down */, FishInHand /* mouth at origin, 0.3 long along +Y */,
    MeatHaunch, FlintLump, LogBundle /* logs along +Z, centred */, Torch, Flute,
    Strand /* of beads, hanging from the origin */, Pelts /* a rolled bundle, across X */,
    // --- animals. Body: centre of the barrel at origin. Heads: neck joint at origin.
    DeerBody, DeerHead, WolfBody, WolfHead, LionBody, LionHead, BearBody, BearHead, MammothBody, MammothHead /* with tusks, no trunk */,
    ThinLeg, ThickLeg /* unit segments like limbs, hoof/paw at y=1 */, MammothLeg, Tail /* unit segment */, TrunkSegment /* unit segment */,
    Ribcage,        // what is left of a carcass, ~0.7 long along Z, resting on y=0
    // --- trees. Stump top is at y=0.35; everything else pivots there, so it can fall.
    Stump,
    PineTrunk, PineCrown,       // origin = top of stump; total ~3.9 tall. Ragged black-green tiers
    BirchTrunk, BirchCrown,     // ~2.8 tall, pale bark, thin russet leaves
    DeadTrunk,                  // bare crooked branches
    Notch,          // pale wedge of fresh wood, ~0.22 wide, facing +Z, origin at trunk axis
    Log,            // 1 long along +Z from the origin, radius 0.13
    // --- other resources
    BushLeaves, BushBerries,    // origin on the ground, ~0.9 wide
    HazelLeaves, HazelNuts,     // ~1.4 tall, many thin stems
    Cattail,                    // a stand of them, ~1.1 tall
    SnareFrame, Hare,           // a bent sapling with a loop at (0.2, 0.3, 0.2); a hare hanging by the neck from the origin
    FlintA, FlintB, FlintC,     // field stone, quarried block, broken slab, all with dark flint in them; origin on the ground
    BlockA, BlockB, BoulderA,   // what cliffs shed, ~1 unit across
    RoundStone,     // a boulder that has rolled before, 1 across, origin in its middle
    Fish,           // ~0.4 long along +Z, for shoals
    Mound,          // a closed grave, 1.5 long along X: earth, a rim of stones, ochre, the slab at its head
    Earth,          // what was dug out of it, a heap ~0.9 long along X
    Cairn,          // pile of stones with a painted hand on a slab, ~0.6 tall
    // --- buildings, centred on their footprint, ground at y=0 with skirts down to y=-0.5
    HearthStones, HearthLogs, HearthTotem,   // fire ring r~0.75; logs in it; standing stone between two planted tusks at the back corner (-1.1,-1.1)
    HearthTent,     // small hide lean-to at (1.0, -1.1)
    Hut,            // 2x2, mammoth-bone and hide dome with a door towards +Z+X, ~1.5 tall
    Rack, RackFood, // 2x2 drying frame; strips of meat and fish hanging from it
    Stockpile, PileWood, PileStone,          // 2x2 low fence and platform; its contents separately
    Lodge,          // 3x3 long A-frame hide hall with antlers over the door, ~2.0 tall
    CampStones,     // 1x1 campfire
    Flame,          // unit flame, r 0.3, height 1, origin at the bottom; drawn with glow = 1, animated by scaling
    Cave, CavePaint, // 3x3 rock with a dark mouth towards +Z+X, ~2.3 tall; the hands its people left around it
    HideFrame,      // 2x2, a hide laced into an upright frame, another pegged out on the ground
    Workshop,       // 2x2, hide awning over a knapping stone, bones and antlers in heaps
    Smokehouse,     // 2x2, tall narrow hide cone, ~2.1 tall
    BoneHouse,      // 3x3, dome of mammoth jaws, skulls and tusks, ~2.0 tall
    SpiritPole,     // 1x1, carved pole with a bear skull, furs and feathers, ~2.2 tall
    Scaffold,       // 1x1x1 of lashed poles, scaled to the building under construction
    // --- for tableaux only, see props.cpp
    Dome,           // a shelter of bent saplings and dry grass, 2.4 wide, 1.9 tall, door towards +Z
    DomeFrame,      // the same, begun: hoops, withies and the first grass
    BareTreeA, BareTreeB,       // ~5 tall, leafless, leaning with the wind
    // --- from here on nothing casts a shadow
    TallReeds,      // ~1.6 tall, arching over, for the edge of the picture
    Tussock, Heath, // ~0.4 tall; the leaves of the heath take the tint
    // --- ground cover
    GrassA, GrassB, Fern, FlowerWhite, FlowerRed, Reeds, Pebbles, Mushroom, Bones,
    Count
};

struct Models {
    engine::MeshBuilder builder;    // holds the vertices of all meshes
    std::array<engine::MeshRange, static_cast<size_t>(M::Count)> range{};
    Figures figures;                // the people
};
Models buildModels(bool portraits);   // portraits: also the finest figures, see kPortraitPixels
// One sculptor per subject; each fills its own entries of `range`.
void sculptPeople(Models& m, bool portraits);
void sculptBeasts(Models& m);
void sculptNature(Models& m);
void sculptCamp(Models& m);
void sculptProps(Models& m);

}  // namespace game
