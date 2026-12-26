// The rule book: every unit, building, resource and technology, as data.
#pragma once
#include <array>
#include <cstdint>
#include <iterator>
#include <string_view>
#include "sim/fixed.h"

namespace sim {

constexpr int kTicksPerSecond = 20;
constexpr int kDayTicks = 300 * kTicksPerSecond;  // one full day and night
constexpr int kDusk = kDayTicks * 78 / 100;        // when night falls
constexpr int kFireside = kDayTicks * 81 / 100;    // the end of the evening round the fire
constexpr int kMealtime = kDayTicks * 74 / 100;    // the one meal of the day
constexpr int kMorning = kDayTicks * 25 / 100;     // cooked meat from the day before goes stale
constexpr int kStoke = kDayTicks * 40 / 100, kBury = kDayTicks * 52 / 100, kUnearth = kMealtime - 40;      // the day of a roasting pit
constexpr int kMaxPop = 30;      // a tribe, not an army: everyone has a name
constexpr int kChildTicks = kDayTicks * 3 / 2;     // a childhood lasts a day and a half
constexpr int kOldAt = kDayTicks * 15;             // too old for children, and slower on their feet
constexpr int kLifetime = kDayTicks * 19, kLongLife = kDayTicks * 23;     // ... and nobody gets older than that
constexpr int kFading = kDayTicks;                 // the last day, and everybody knows it
constexpr int kDownedTicks = 45 * kTicksPerSecond;   // how long a fallen person can still be saved; halved with every further fall
constexpr int kFrozenTicks = 30 * kTicksPerSecond;   // ... if it was the cold; beside a fire the clock stands still
constexpr int kTendTicks = 5 * kTicksPerSecond;
constexpr int kGriefTicks = 120 * kTicksPerSecond;
constexpr int kMissing = kDayTicks;                  // how long their own people are heavy-hearted, see kin.cpp
constexpr int kSickTicks = 120 * kTicksPerSecond;
constexpr int kWarm = 1000;                          // full body warmth
constexpr int kHardWinter = 125;                     // a hard winter's fire eats so much, in percent of what it takes in a gentle one
constexpr int kMeal = 10, kWinterMeal = 14;          // food per person and evening
constexpr int kLoot = 120;                           // what one raider drags home from a plundered store
constexpr int kDryTicks = 30, kSmokeTicks = 20;      // to dry one piece of meat on a rack by day; to smoke one, day and night
constexpr int kMarrow = 3;                           // meals' worth of fat in a bone
constexpr int kHare = 10;                            // meat on one
constexpr int kSnares = 8, kTrapPits = 8;            // more than that nobody can look after
constexpr int kFeverAt = kChildTicks * 2 / 3;        // one child in three catches a fever this long before it is grown
constexpr int kPitMeat = 60;                         // pieces of raw meat one storage pit keeps cold
constexpr int kRoast = 60, kRoastWood = 6;           // pieces of raw meat a roasting pit holds, and what heats its stones
constexpr int roasted(int raw) { return raw * 8 / 5; }   // what it makes of them. An open fire makes five of four
constexpr int kLongest = 24, kWidest = 8;            // steps in one order: along a fence or ditch, and across ground to be levelled
constexpr int kFirstFire = 60;                       // wood for the ring of stones that is a hearth on the march
constexpr int kPack = 40;                            // what a grown person carries on the march
constexpr int kEmberTicks = kDayTicks * 3 / 4;       // embers wrapped in moss and fungus live this long
constexpr int kSpent = 1000;                         // nothing left in the legs
constexpr int kGoodLand = 17;                        // this near to the middle of it, one has arrived
constexpr int kWavers = 40, kBreaks = 20;             // courage, of 100: below the first they give ground, below the second they run
constexpr int kLampTicks = 12 * kTicksPerSecond;      // one piece of fat in a lamp
constexpr int kLampWood = 2;                         // ... and in a hearth it does for so many armfuls, burning low: as much as three lamps
constexpr int kSeals = 10;                           // along the last shore
constexpr int kPlayers = 3;  // 0 is nature

enum class Type : uint8_t {
    None,
    Gatherer, Hunter,
    Deer, Wolf, Lion, Bear, Mammoth, Seal, Carcass, Grave,
    Tree, BerryBush, Flint, Shoal, Reeds, Hazel,
    Hearth, Hut, DryingRack, Stockpile, Lodge, Campfire, Cave,
    HideFrame, Workshop, Smokehouse, BoneHouse, SpiritPole, Snare,
    StoragePit, TrapPit, RoastPit, EarthHouse, Fence, Palisade, Gate,
    Ditch, Level,              // only sites: once they are done nothing stands there, but the land has changed
    Boulder,
    TallStone, OldTree, Spring,        // where the tribes of a valley meet, see meeting.cpp: one of them stands there
    Count
};
enum class Res : uint8_t { Food, Wood, Stone, Count };
enum class Tech : uint8_t { HaftedAxe, Baskets, BoneHooks, Furs, Atlatl, ToolAge, FurCoats, Boots, Shields, BonePicks, Harpoons, Flute, Figures, Grindstone, Boiling, Palisades, Lamps, Count };
enum class Season : uint8_t { Spring, Summer, Autumn, Winter };
enum class Kind : uint8_t { None, Human, Animal, Resource, Building, Marker, Loose };

// What an animal leaves besides meat. Whoever butchers it skins it first and takes the bones after.
struct Parts {
    int hide = 0, fur = 0, bone = 0, ivory = 0, fat = 0;
    constexpr bool any() const { return hide || fur || bone || ivory || fat; }
    constexpr bool covers(const Parts& p) const { return hide >= p.hide && fur >= p.fur && bone >= p.bone && ivory >= p.ivory && fat >= p.fat; }
    constexpr void add(const Parts& p, int sign = 1) { hide += sign * p.hide; fur += sign * p.fur; bone += sign * p.bone; ivory += sign * p.ivory; fat += sign * p.fat; }
};
struct Cost {
    int food = 0, wood = 0, stone = 0;
    Parts parts{};
};

struct Def {
    const char* name = "";
    Kind kind = Kind::None;
    int hp = 0;
    Fixed speed{};        // tiles per second
    Fixed radius{};       // body radius; buildings use footprint instead
    int footprint = 0;    // tiles per side, 0 for mobile things
    int sight = 0;
    int damage = 0;
    Fixed range{};
    int reload = 0;       // ticks between blows
    Cost cost{};
    int makeTicks = 0;    // training or construction time
    int amount = 0;       // resources held
    Res res = Res::Food;
    int pop = 0;          // people it houses
    Parts parts{};        // what is on the carcass
    Tech needs = Tech::Count;   // cannot be built before this is known
    const char* blurb = "";
};

constexpr int index(Type t) { return static_cast<int>(t); }

inline constexpr auto kDefs = [] {
    std::array<Def, static_cast<size_t>(Type::Count)> d{};
    auto at = [&](Type t) -> Def& { return d[static_cast<size_t>(t)]; };
    at(Type::Gatherer) = {.name = "Gatherer", .kind = Kind::Human, .hp = 40, .speed = 1.7_fx, .radius = 0.33_fx,
        .sight = 7, .damage = 4, .range = 2.6_fx, .reload = 34, .cost = {100, 0, 0}, .makeTicks = 1500,
        .blurb = "Forages, fishes, fells trees, knaps flint and builds."};
    at(Type::Hunter) = {.name = "Hunter", .kind = Kind::Human, .hp = 65, .speed = 2.0_fx, .radius = 0.33_fx,
        .sight = 9, .damage = 9, .range = 4.2_fx, .reload = 32, .cost = {0, 20, 10}, .makeTicks = 200,
        .blurb = "Throws spears and carries the kill home. Guards the tribe and brings down big game."};
    at(Type::Deer) = {.name = "Deer", .kind = Kind::Animal, .hp = 16, .speed = 2.5_fx, .radius = 0.35_fx,
        .sight = 4, .amount = 90, .parts = {.hide = 8, .bone = 5, .fat = 5}};
    at(Type::Wolf) = {.name = "Wolf", .kind = Kind::Animal, .hp = 32, .speed = 2.3_fx, .radius = 0.35_fx,
        .sight = 6, .damage = 6, .range = 0.5_fx, .reload = 28, .amount = 30, .parts = {.fur = 5, .bone = 2}};
    at(Type::Lion) = {.name = "Cave lion", .kind = Kind::Animal, .hp = 120, .speed = 2.6_fx, .radius = 0.45_fx,
        .sight = 7, .damage = 11, .range = 0.6_fx, .reload = 32, .amount = 110, .parts = {.fur = 12, .bone = 5}};
    at(Type::Bear) = {.name = "Cave bear", .kind = Kind::Animal, .hp = 220, .speed = 1.9_fx, .radius = 0.55_fx,
        .sight = 5, .damage = 15, .range = 0.6_fx, .reload = 40, .amount = 260, .parts = {.fur = 16, .bone = 10, .fat = 50}};
    at(Type::Mammoth) = {.name = "Mammoth", .kind = Kind::Animal, .hp = 260, .speed = 1.35_fx, .radius = 0.9_fx,
        .sight = 6, .damage = 26, .range = 0.8_fx, .reload = 44, .amount = 450, .parts = {.hide = 24, .bone = 24, .ivory = 8, .fat = 60}};
    at(Type::Seal) = {.name = "Seal", .kind = Kind::Animal, .hp = 26, .speed = 1.0_fx, .radius = 0.4_fx,
        .sight = 5, .amount = 110, .parts = {.hide = 6, .bone = 3, .fat = 45}};
    at(Type::Carcass) = {.name = "Carcass", .kind = Kind::Resource, .radius = 0.4_fx, .amount = 1};
    at(Type::Grave) = {.name = "Cairn", .kind = Kind::Marker, .radius = 0.3_fx};
    at(Type::Tree) = {.name = "Tree", .kind = Kind::Resource, .radius = 0.25_fx, .footprint = 1, .amount = 80, .res = Res::Wood};
    at(Type::BerryBush) = {.name = "Berry bush", .kind = Kind::Resource, .radius = 0.4_fx, .footprint = 1, .amount = 90};
    at(Type::Flint) = {.name = "Flint outcrop", .kind = Kind::Resource, .radius = 0.45_fx, .footprint = 1, .amount = 260, .res = Res::Stone};
    at(Type::Shoal) = {.name = "Fish shoal", .kind = Kind::Resource, .radius = 0.4_fx, .amount = 160};
    at(Type::Reeds) = {.name = "Cattails", .kind = Kind::Resource, .radius = 0.4_fx, .amount = 45};
    at(Type::Hazel) = {.name = "Hazel", .kind = Kind::Resource, .radius = 0.4_fx, .footprint = 1, .amount = 110};
    at(Type::Hearth) = {.name = "Hearth", .kind = Kind::Building, .hp = 700, .footprint = 3, .sight = 11,
        .cost = {0, 300, 100}, .makeTicks = 2400, .amount = 400, .pop = 8,
        .blurb = "The fire at the heart of the tribe. It cooks, it warms, and beasts fear it. It eats wood."};
    at(Type::Hut) = {.name = "Hide hut", .kind = Kind::Building, .hp = 220, .footprint = 2, .sight = 4,
        .cost = {0, 40, 0, {.hide = 4}}, .makeTicks = 360, .pop = 4, .blurb = "Sleeps four. People go in to sleep, to get warm and to mend, twice as fast as beside the fire. It is only warm with a burning fire not far off, and hardly anybody mends in the cold."};
    at(Type::DryingRack) = {.name = "Drying rack", .kind = Kind::Building, .hp = 160, .footprint = 2, .sight = 4,
        .cost = {0, 60, 0}, .makeTicks = 360, .amount = 100, .blurb = "Wind and sun turn raw meat and fish into dried meat, which keeps for good. By day only, not in winter. Food can be brought here instead of to the hearth."};
    at(Type::Stockpile) = {.name = "Stockpile", .kind = Kind::Building, .hp = 200, .footprint = 2, .sight = 4,
        .cost = {0, 60, 0}, .makeTicks = 360, .blurb = "Wood and flint are brought here instead of to the hearth. Put it right beside trees or flint and save the long walk. Axes and baskets are learned here."};
    at(Type::Lodge) = {.name = "Hunting lodge", .kind = Kind::Building, .hp = 320, .footprint = 3, .sight = 6,
        .cost = {0, 110, 20}, .makeTicks = 600, .blurb = "Grown gatherers learn the spear here."};
    at(Type::Campfire) = {.name = "Campfire", .kind = Kind::Building, .hp = 60, .footprint = 1, .sight = 7,
        .cost = {0, 20, 0}, .makeTicks = 100, .blurb = "Warmth, light and cooking away from home. As long as it stands it eats nearly half as much wood as the hearth, in winter too."};
    at(Type::HideFrame) = {.name = "Tanning frame", .kind = Kind::Building, .hp = 140, .footprint = 2, .sight = 4,
        .cost = {0, 40, 0, {.bone = 2}}, .makeTicks = 360, .blurb = "Hides are scraped and stretched here. All clothing is sewn at the frame."};
    at(Type::Workshop) = {.name = "Knapping floor", .kind = Kind::Building, .hp = 180, .footprint = 2, .sight = 4,
        .cost = {0, 50, 20}, .makeTicks = 420, .blurb = "Bone, antler and ivory become tools, music and figures."};
    at(Type::Smokehouse) = {.name = "Smokehouse", .kind = Kind::Building, .hp = 200, .footprint = 2, .sight = 4,
        .cost = {0, 70, 0, {.hide = 8}}, .makeTicks = 480, .blurb = "Smokes raw meat and fish so that it keeps for good: day and night, winter too, and much faster than a rack. It burns a little wood."};
    at(Type::BoneHouse) = {.name = "Mammoth-bone house", .kind = Kind::Building, .hp = 600, .footprint = 3, .sight = 5,
        .cost = {0, 60, 0, {.hide = 16, .bone = 40}}, .makeTicks = 1100, .pop = 10,
        .needs = Tech::ToolAge, .blurb = "Skulls, jaws and tusks under heavy hides. Sleeps ten, and holds the warmth as a cave does."};
    at(Type::SpiritPole) = {.name = "Spirit pole", .kind = Kind::Building, .hp = 120, .footprint = 1, .sight = 6,
        .cost = {0, 40, 0, {.fur = 3, .bone = 6}}, .makeTicks = 300, .blurb = "The dead are remembered here. The tribe mourns half as long."};
    at(Type::Snare) = {.name = "Snare", .kind = Kind::Building, .hp = 20, .footprint = 1, .sight = 1,
        .cost = {0, 8, 0}, .makeTicks = 120, .blurb = "A loop of cord on a hare's path. Set several, 6 steps or more from any building and 4 from each other. One person, or a child, goes round them all and brings home meat and fur."};
    // Works in the earth, see earth.cpp.
    at(Type::StoragePit) = {.name = "Storage pit", .kind = Kind::Building, .hp = 120, .footprint = 1, .sight = 2,
        .cost = {0, 20, 0}, .makeTicks = 460, .blurb = "Dug down to where the earth is always cold, and covered. Sixty pieces of raw meat or fish keep in it far longer, and thieves do not find them. Hunters and fishers can bring their catch here instead of to the hearth."};
    at(Type::TrapPit) = {.name = "Trap pit", .kind = Kind::Building, .hp = 60, .footprint = 1, .sight = 1,
        .cost = {0, 8, 0}, .makeTicks = 420, .blurb = "A hole deeper than a deer can jump out of, hidden under twigs and grass. A grazing deer may smell people and step round it, a running one falls in. Whoever dug it goes round the pits and snares, kills what is in there and covers it again."};
    at(Type::RoastPit) = {.name = "Roasting pit", .kind = Kind::Building, .hp = 120, .footprint = 1, .sight = 2,
        .cost = {0, 20, 10}, .makeTicks = 460, .blurb = "In the morning a fire heats its stones, at noon the meat goes in under the earth, and for the evening it is opened: a quarter more food than from the spit. A storage pit keeps meat for it."};
    at(Type::EarthHouse) = {.name = "Earth house", .kind = Kind::Building, .hp = 420, .footprint = 3, .sight = 4,
        .cost = {0, 70, 0, {.hide = 8, .bone = 6}}, .makeTicks = 1300, .pop = 6,
        .needs = Tech::BonePicks, .blurb = "A room sunk into the ground under a low roof of poles, bones and turf. Sleeps six, holds the warmth as a cave does, and embers can be carried to it from further off than to a hut. Grass fires pass over it."};
    at(Type::Fence) = {.name = "Brush fence", .kind = Kind::Building, .hp = 40, .footprint = 1,
        .cost = {0, 3, 0}, .makeTicks = 60, .blurb = "Poles and brushwood. Deer run along it and not through it, so two of them drive a herd into a trap or over an edge. Wolves stay outside as well. People climb over, a lion jumps, bears and mammoths tread it down."};
    at(Type::Palisade) = {.name = "Palisade", .kind = Kind::Building, .hp = 260, .footprint = 1,
        .cost = {0, 8, 0}, .makeTicks = 150, .needs = Tech::Palisades, .blurb = "Pointed trunks side by side. No beast gets through, and raiders have to break it down. Your own people climb over on a notched log, which takes time: better leave them a gate."};
    at(Type::Gate) = {.name = "Gate", .kind = Kind::Building, .hp = 180, .footprint = 1,
        .cost = {0, 20, 0}, .makeTicks = 240, .needs = Tech::Palisades, .blurb = "A way through the palisade for your own people and for friends. It gives way sooner than the wall."};
    at(Type::Ditch) = {.name = "Ditch and bank", .kind = Kind::Building, .hp = 60, .footprint = 1,
        .makeTicks = 260, .needs = Tech::BonePicks, .blurb = "The earth is thrown up as a bank on the side of your nearest hearth. Everybody is slow in it, beasts would rather go round, rolling stones stop there, and grass does not burn across bare earth. Near a shore it fills with water."};
    at(Type::Level) = {.name = "Level the ground", .kind = Kind::Building, .hp = 60, .footprint = 1,
        .makeTicks = 110, .blurb = "Cut away what is too high and fill what is too low, over a stretch of up to eight steps by eight. Ditches and banks disappear in the same way."};
    at(Type::Boulder) = {.name = "Boulder", .kind = Kind::Loose, .radius = 0.5_fx};
    // As old as anybody can tell, and nobody would lay a hand on them.
    at(Type::TallStone) = {.name = "Tall Stone", .kind = Kind::Marker, .radius = 1, .footprint = 2,
        .blurb = "Nobody knows who raised it. Every hand on it belonged to somebody who found a partner here."};
    at(Type::OldTree) = {.name = "Old Tree", .kind = Kind::Marker, .radius = 1, .footprint = 2,
        .blurb = "It stood here before there were people in the valley. Whoever finds a partner under it ties something to a branch."};
    at(Type::Spring) = {.name = "White Water", .kind = Kind::Marker, .radius = 1.5_fx, .footprint = 3,
        .blurb = "It springs out of the bare rock and never dries up. Whoever finds a partner here leaves a hand on the stone beside it."};
    // Nobody builds a cave. It is found, and somebody usually lives in it already.
    at(Type::Cave) = {.name = "Cave", .kind = Kind::Building, .hp = 500, .footprint = 3, .sight = 5, .pop = 6,
        .blurb = "Dry and out of the wind. Sleeps six, food spoils half as fast in it, and with a fire at its mouth it is the warmest place in the valley."};
    return d;
}();
constexpr const Def& def(Type t) { return kDefs[static_cast<size_t>(t)]; }

struct TechDef {
    const char* name;
    const char* blurb;
    Type at;
    Cost cost;
    int ticks;
    Tech needs = Tech::Count;   // what must be known first
};
inline constexpr std::array<TechDef, static_cast<size_t>(Tech::Count)> kTechs{{
    {"Hafted axe", "Stone bound to wood. Trees fall a third faster.", Type::Stockpile, {60, 40, 20}, 500},
    {"Woven baskets", "Gatherers carry five more.", Type::Stockpile, {80, 60, 0}, 500},
    {"Bone hooks", "Fishers rarely miss their strike.", Type::DryingRack, {40, 20, 0, {.bone = 4}}, 400},
    {"Sewn hides", "Bone needle and sinew. The cold bites half as fast.", Type::HideFrame, {40, 0, 0, {.hide = 10, .bone = 3}}, 500},
    {"Atlatl", "The spear-thrower. Longer reach, harder blows.", Type::Lodge, {60, 50, 20, {.bone = 8}}, 700},
    {"Tool Age", "Carry the tribe's knowledge into a new age.", Type::Hearth, {250, 100, 60, {.hide = 10, .bone = 15}}, 1600, Tech::Furs},
    {"Fur coats", "Wolf, lion and bear on the shoulders. The cold bites half as fast once more.", Type::HideFrame, {40, 0, 0, {.hide = 6, .fur = 16, .bone = 3}}, 600, Tech::Furs},
    {"Hide boots", "Everybody walks a tenth faster.", Type::HideFrame, {40, 0, 0, {.hide = 14, .bone = 2}}, 450, Tech::Furs},
    {"Hide shields", "Hunters take a quarter less harm from claws and spears.", Type::Lodge, {40, 50, 0, {.hide = 18}}, 600},
    {"Antler picks", "Flint breaks loose a third faster, and digging goes half again as fast. Earth houses and ditches can be dug.", Type::Workshop, {40, 30, 0, {.bone = 8}}, 450},
    {"Barbed harpoons", "Every catch brings three more fish, and a seal that is hit cannot slip back into the sea so fast.", Type::Workshop, {60, 30, 0, {.bone = 12}}, 550, Tech::BoneHooks},
    {"Bone flute", "Music against sorrow. Mourning passes twice as fast.", Type::Workshop, {40, 0, 0, {.bone = 6}}, 400},
    {"Ivory figures", "A small carved mother in every hand. Children come in two thirds of the time.", Type::Workshop, {80, 0, 20, {.ivory = 6}}, 800, Tech::ToolAge},
    {"Grindstone", "Cattail roots are pounded into flour. They feed half as many again.", Type::Workshop, {30, 0, 40}, 450},
    {"Boiling stones", "Hot stones in a hide full of water draw the grease out of every bone. Bones give twice the fat.", Type::HideFrame, {30, 30, 0, {.hide = 6}}, 450},
    {"Palisades", "Trunks are pointed, set in the earth and lashed together: palisades and gates.", Type::Lodge, {80, 100, 40}, 700, Tech::ToolAge},
    {"Stone lamps", "A hollow stone, a wick of moss, and fat. Where no fire is near, whoever is inside burns a little fat and stays warm. When the wood is gone, the hearth burns low on fat as well.", Type::Workshop, {40, 0, 30, {.fat = 6}}, 450},
}};
constexpr const TechDef& def(Tech t) { return kTechs[static_cast<size_t>(t)]; }

constexpr Cost kGraveSpear{0, 5, 5, {}};                     // burial.cpp: what goes into the ground with a hunter
constexpr uint8_t kWithBeads = 1, kWithSpear = 2;
constexpr int kGraveDug = 20 * kTicksPerSecond, kGraveClosed = 36 * kTicksPerSecond;
constexpr Cost kBeadCost{0, 0, 0, {.bone = 4}};              // a strand of beads

constexpr int fuelRoom(Type t) { return t == Type::Hearth ? 60 : t == Type::RoastPit ? kRoastWood : 20; }   // armfuls of wood a fire holds

constexpr bool isHuman(Type t) { return def(t).kind == Kind::Human; }
constexpr bool isAnimal(Type t) { return def(t).kind == Kind::Animal; }
constexpr bool isMobile(Type t) { return isHuman(t) || isAnimal(t); }
constexpr bool isRoof(Type t) { return t == Type::Hut || t == Type::Cave || t == Type::BoneHouse || t == Type::EarthHouse; }
constexpr bool isBuilding(Type t) { return def(t).kind == Kind::Building; }
constexpr bool isBarrier(Type t) { return t == Type::Fence || t == Type::Palisade || t == Type::Gate; }
constexpr bool isLandmark(Type t) { return t == Type::TallStone || t == Type::OldTree || t == Type::Spring; }
constexpr bool isEarthwork(Type t) { return t == Type::Ditch || t == Type::Level; }
constexpr bool isTrap(Type t) { return t == Type::Snare || t == Type::TrapPit; }
constexpr bool isLine(Type t) { return t == Type::Fence || t == Type::Palisade || t == Type::Ditch; }       // laid out from here to there
constexpr bool isDug(Type t) { return t == Type::StoragePit || t == Type::TrapPit || t == Type::RoastPit || t == Type::EarthHouse || isEarthwork(t); }    // hard work in frozen ground
constexpr bool liesLow(Type t) { return t == Type::StoragePit || t == Type::TrapPit || isEarthwork(t); }    // nothing of it stands in anybody's way
constexpr bool isPlant(Type t) { return t == Type::BerryBush || t == Type::Reeds || t == Type::Hazel; }
constexpr bool isResource(Type t) { return def(t).kind == Kind::Resource; }

inline constexpr const char* kNames[] = {
    "Aru", "Bena", "Koro", "Isha", "Tavi", "Mungo", "Oru", "Sefa", "Dak", "Nuri", "Hale", "Yara", "Bruk", "Emi", "Goran", "Lune",
    "Tok", "Ansa", "Rukh", "Mika", "Ulla", "Vek", "Sorrel", "Ama", "Keth", "Ibi", "Horn", "Zuri", "Ott", "Fenna", "Jar", "Nema",
    "Ash", "Wila", "Gur", "Tamsin", "Eko", "Rowan", "Skar", "Oona", "Brin", "Kaya", "Dov", "Marra", "Pell", "Suri", "Thorn", "Vala",
    "Arn", "Bryn", "Cade", "Dara", "Esk", "Fia", "Garr", "Hesta", "Inka", "Joss", "Kell", "Liv", "Moss", "Nild", "Orla", "Pike",
    "Quill", "Reva", "Sten", "Tove", "Una", "Varg", "Wren", "Yric", "Zel", "Birk", "Cora", "Dunn", "Elva", "Finn", "Greta", "Hob",
    "Ilse", "Jorn", "Kestrel", "Lark", "Mab", "Nock", "Olin", "Petra", "Runa", "Sigg", "Tarn", "Ursa",
    "Alma", "Bo", "Dagny", "Edda", "Falk", "Gerd", "Hild", "Ivo", "Juna", "Kari", "Loke", "Meret", "Nils", "Odd", "Pia", "Rask",
    "Saga", "Tor", "Ylva", "Asta", "Bera", "Cuan", "Disa", "Egil", "Frode", "Hanne", "Isak", "Jutta", "Leif", "Milla", "Njal", "Osk"};
constexpr int kNameCount = static_cast<int>(sizeof(kNames) / sizeof(kNames[0]));
constexpr bool her(int name) {      // a woman's name?
    constexpr std::string_view hers[] = {"Bena", "Isha", "Sefa", "Nuri", "Yara", "Emi", "Lune", "Ansa", "Mika", "Ulla", "Sorrel", "Ama", "Ibi", "Zuri", "Fenna", "Nema",
        "Wila", "Tamsin", "Oona", "Kaya", "Marra", "Suri", "Vala", "Bryn", "Dara", "Fia", "Hesta", "Inka", "Liv", "Nild", "Orla", "Reva", "Tove",
        "Una", "Wren", "Zel", "Cora", "Elva", "Greta", "Ilse", "Kestrel", "Lark", "Mab", "Petra", "Runa", "Ursa",
        "Alma", "Dagny", "Edda", "Gerd", "Hild", "Juna", "Kari", "Meret", "Pia", "Saga", "Ylva", "Asta", "Bera", "Disa", "Hanne", "Jutta", "Milla"};
    for (const std::string_view n : hers) if (n == kNames[name % kNameCount]) return true;
    return false;
}

// Gathering happens in strokes, so what the player sees is exactly what the economy does:
// a stroke lasts `cycle` ticks and pays out on tick `strike`.
struct Stroke {
    int cycle, strike, yield;
};
constexpr Stroke strokeFor(Type t) {
    switch (t) {
        case Type::Tree: return {26, 15, 1};
        case Type::BerryBush: return {26, 16, 1};
        case Type::Reeds: return {36, 20, 1};
        case Type::Hazel: return {30, 18, 2};
        case Type::Flint: return {30, 17, 1};
        case Type::Shoal: return {90, 52, 5};
        case Type::Carcass: return {18, 10, 1};
        default: return {20, 10, 0};
    }
}
constexpr int kFellStrokes = 9;    // blows before a tree comes down

// How big a tree has grown, from its seed. The rules fell it by this, and it is drawn by this.
constexpr bool ancient(uint32_t seed) { return chance(seed + 57) < 0.05_fx; }      // one in twenty was old when the ice came
constexpr Fixed treeGirth(uint32_t seed) { return ancient(seed) ? 1.65_fx : 0.92_fx + 0.34_fx * chance(seed + 1); }
constexpr Fixed treeTall(uint32_t seed) { return ancient(seed) ? 1.45_fx + 0.25_fx * chance(seed + 2) : 0.85_fx + 0.65_fx * chance(seed + 58); }
constexpr Fixed trunkLength(uint32_t seed) { return 2.9_fx * treeGirth(seed) * treeTall(seed); }
constexpr Fixed boulderRadius(uint32_t seed) { return 0.38_fx + 0.24_fx * chance(seed + 3); }
constexpr int kHeave = 55;         // ticks one person needs to set a boulder rolling

// How far north. Every land lies a good way beyond the last, and the sun follows from its latitude: a year has six days, so the thaw
// and autumn are the equinoxes and the solstice falls between the two days of winter. The test "sun" does the sum.
struct Sun { int dawn = 0, dusk = 0; };     // in thousandths of a day. Both 0: it does not rise. 0 and 1000: it does not set
struct Country {
    const char* name;
    int latitude;
    int colder;             // degrees, in summer half of it
    int trees;              // of a hundred that would stand in the valley
    Sun winter, between, summer;
    const char* blurb;
};
inline constexpr Country kNorth[] = {
    {"The valley", 50, 0, 100, {323, 677}, {250, 750}, {177, 823}, "Woods, lakes and neighbours."},
    {"The thin woods", 58, 4, 70, {351, 649}, {250, 750}, {149, 851}, "Half the trees, no hazel, and a winter day of seven hours."},
    {"The last trees", 66, 8, 36, {406, 594}, {250, 750}, {94, 906}, "A few trees by the water. In winter the sun hardly clears the hills."},
    {"The bare land", 72, 14, 6, {0, 0}, {250, 750}, {0, 1000}, "Great herds, mammoths, ivory, and almost nothing that burns. All winter long the sun does not rise."},
    {"The end of the land", 78, 20, 0, {0, 0}, {250, 750}, {0, 1000}, "Beyond it is only the sea. Seals come ashore, and one night lasts from autumn to the thaw."},
};
constexpr int kFarthest = static_cast<int>(std::size(kNorth)) - 1;

}  // namespace sim
