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
    GlCount
};
static_assert(GlHand == 47 && GlHandPrint2 == 57);  // surface.glsl paints these on the cave wall
constexpr int kGlyphCell = 128;
// R8 pixels of a (columns * kGlyphCell)^2 sheet.
std::vector<uint8_t> rasteriseGlyphs(int columns);

}  // namespace engine
