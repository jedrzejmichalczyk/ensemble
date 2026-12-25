// Cave-painting pictographs, described as strokes and rasterised at start-up.
#pragma once
#include <cstdint>
#include <vector>

namespace engine {

enum Glyph : int {
    GlFood, GlRaw, GlWood, GlStone, GlPeople, GlSun, GlMoon, GlSnow,             // status bar
    GlGatherer, GlHunter, GlChild, GlFire, GlHut, GlRack, GlStockpile, GlLodge, GlCampfire,
    GlAxe, GlBasket, GlHook, GlHides, GlAtlatl, GlToolAge,
    GlFur, GlBone, GlTusk, GlFrame, GlKnapping, GlSmokehouse, GlBoneHouse, GlSpiritPole,
    GlCoat, GlBoot, GlShield, GlPick, GlHarpoon, GlFlute, GlFigure,
    GlAttack, GlStop, GlRest, GlCancel, GlGrief, GlSick, GlCold, GlHeart, GlSkull,
    GlHand, GlDeer, GlMammoth, GlBison, GlWolf, GlBear, GlFish, GlSpiral, GlHunt, GlDance, GlHandPrint2,   // cave wall
    GlRoot, GlNut, GlDried, GlFat, GlSnare, GlBeads,                                      // the larder
    GlDig, GlStoragePit, GlTrapPit, GlRoastPit, GlEarthHouse, GlFence, GlPalisade, GlGate, GlDitch, GlLevel,           // works in the earth
    GlLamp, GlSeal, GlNorth,                                                              // the north
    GlCount
};
static_assert(GlHand == 47 && GlHandPrint2 == 57);  // surface.glsl paints these on the cave wall
constexpr int kGlyphCell = 128, kGlyphColumns = 8, kGlyphRows = 10;    // of the sheet; pictures.glsl counts on them
static_assert(GlCount <= kGlyphColumns * kGlyphRows);
std::vector<uint8_t> rasteriseGlyphs();     // its pixels, R8

}  // namespace engine
