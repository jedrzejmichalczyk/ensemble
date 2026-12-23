// The rule book: every unit, building, resource and technology, as data.
#pragma once
#include <array>
#include <cstdint>
#include "sim/fixed.h"

namespace sim {

constexpr int kTicksPerSecond = 20;
constexpr int kDayTicks = 300 * kTicksPerSecond;  // one full day and night
constexpr int kMaxPop = 30;      // a tribe, not an army: everyone has a name
constexpr int kChildTicks = kDayTicks * 3 / 2;     // a childhood lasts a day and a half
constexpr int kDownedTicks = 45 * kTicksPerSecond;   // how long a fallen person can still be saved; halved with every further fall
constexpr int kTendTicks = 5 * kTicksPerSecond;
constexpr int kGriefTicks = 120 * kTicksPerSecond;
constexpr int kSickTicks = 120 * kTicksPerSecond;
constexpr int kWarm = 1000;                          // full body warmth
constexpr int kMeal = 10, kWinterMeal = 14;          // food per person and evening
constexpr int kLoot = 120;                           // what one raider drags home from a plundered store
constexpr int kKeeps = 200;                          // food that a hearth or a drying rack keeps from going bad; a cave twice as much
constexpr int kFeverAt = kChildTicks * 2 / 3;        // one child in three catches a fever this long before it is grown
constexpr int kPlayers = 3;  // 0 is nature

enum class Type : uint8_t {
    None,
    Gatherer, Hunter,
    Deer, Wolf, Lion, Bear, Mammoth, Carcass, Grave,
    Tree, BerryBush, Flint, Shoal,
    Hearth, Hut, DryingRack, Stockpile, Lodge, Campfire, Cave,
    Count
};
enum class Res : uint8_t { Food, Wood, Stone, Count };
enum class Tech : uint8_t { HaftedAxe, Baskets, BoneHooks, Furs, Atlatl, ToolAge, Count };
enum class Kind : uint8_t { None, Human, Animal, Resource, Building, Marker };

struct Cost {
    int food = 0, wood = 0, stone = 0;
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
        .sight = 4, .amount = 90};
    at(Type::Wolf) = {.name = "Wolf", .kind = Kind::Animal, .hp = 32, .speed = 2.3_fx, .radius = 0.35_fx,
        .sight = 6, .damage = 6, .range = 0.5_fx, .reload = 28, .amount = 30};
    at(Type::Lion) = {.name = "Cave lion", .kind = Kind::Animal, .hp = 105, .speed = 2.6_fx, .radius = 0.45_fx,
        .sight = 7, .damage = 11, .range = 0.6_fx, .reload = 32, .amount = 110};
    at(Type::Bear) = {.name = "Cave bear", .kind = Kind::Animal, .hp = 180, .speed = 1.9_fx, .radius = 0.55_fx,
        .sight = 5, .damage = 15, .range = 0.6_fx, .reload = 40, .amount = 260};
    at(Type::Mammoth) = {.name = "Mammoth", .kind = Kind::Animal, .hp = 260, .speed = 1.35_fx, .radius = 0.9_fx,
        .sight = 6, .damage = 26, .range = 0.8_fx, .reload = 44, .amount = 450};
    at(Type::Carcass) = {.name = "Carcass", .kind = Kind::Resource, .radius = 0.4_fx, .amount = 1};
    at(Type::Grave) = {.name = "Cairn", .kind = Kind::Marker, .radius = 0.3_fx};
    at(Type::Tree) = {.name = "Tree", .kind = Kind::Resource, .radius = 0.25_fx, .footprint = 1, .amount = 80, .res = Res::Wood};
    at(Type::BerryBush) = {.name = "Berry bush", .kind = Kind::Resource, .radius = 0.4_fx, .footprint = 1, .amount = 160};
    at(Type::Flint) = {.name = "Flint outcrop", .kind = Kind::Resource, .radius = 0.45_fx, .footprint = 1, .amount = 260, .res = Res::Stone};
    at(Type::Shoal) = {.name = "Fish shoal", .kind = Kind::Resource, .radius = 0.4_fx, .amount = 300};
    at(Type::Hearth) = {.name = "Hearth", .kind = Kind::Building, .hp = 700, .footprint = 3, .sight = 11,
        .cost = {0, 300, 100}, .makeTicks = 2400, .amount = 400, .pop = 8,
        .blurb = "The fire at the heart of the tribe. It cooks, it warms, and beasts fear it. It eats wood."};
    at(Type::Hut) = {.name = "Hide hut", .kind = Kind::Building, .hp = 220, .footprint = 2, .sight = 4,
        .cost = {0, 40, 0}, .makeTicks = 360, .pop = 4, .blurb = "Sleeps four. The hurt and the sick mend here. It is only warm with a burning fire not far off."};
    at(Type::DryingRack) = {.name = "Drying rack", .kind = Kind::Building, .hp = 160, .footprint = 2, .sight = 4,
        .cost = {0, 60, 0}, .makeTicks = 360, .amount = 100, .blurb = "Food store. Raw meat and fish no longer rot, and every rack keeps 200 more food from going bad."};
    at(Type::Stockpile) = {.name = "Stockpile", .kind = Kind::Building, .hp = 200, .footprint = 2, .sight = 4,
        .cost = {0, 60, 0}, .makeTicks = 360, .blurb = "Store for wood and flint."};
    at(Type::Lodge) = {.name = "Hunting lodge", .kind = Kind::Building, .hp = 320, .footprint = 3, .sight = 6,
        .cost = {0, 110, 20}, .makeTicks = 600, .blurb = "Grown gatherers learn the spear here."};
    at(Type::Campfire) = {.name = "Campfire", .kind = Kind::Building, .hp = 60, .footprint = 1, .sight = 7,
        .cost = {0, 20, 0}, .makeTicks = 100, .blurb = "Warmth, light and cooking away from home. Burns wood."};
    // Nobody builds a cave. It is found, and somebody usually lives in it already.
    at(Type::Cave) = {.name = "Cave", .kind = Kind::Building, .hp = 500, .footprint = 3, .sight = 5, .pop = 6,
        .blurb = "Dry and out of the wind. Sleeps six, keeps 400 food cool, and with a fire at its mouth it is the warmest place in the valley."};
    return d;
}();
constexpr const Def& def(Type t) { return kDefs[static_cast<size_t>(t)]; }

struct TechDef {
    const char* name;
    const char* blurb;
    Type at;
    Cost cost;
    int ticks;
};
inline constexpr std::array<TechDef, static_cast<size_t>(Tech::Count)> kTechs{{
    {"Hafted axe", "Stone bound to wood. Trees fall a third faster.", Type::Stockpile, {60, 40, 20}, 500},
    {"Woven baskets", "Gatherers carry five more.", Type::Stockpile, {80, 60, 0}, 500},
    {"Bone hooks", "Fishers rarely miss their strike.", Type::DryingRack, {60, 30, 0}, 400},
    {"Sewn hides", "Bone needle and sinew. The cold bites half as fast.", Type::DryingRack, {60, 0, 20}, 500},
    {"Atlatl", "The spear-thrower. Longer reach, harder blows.", Type::Lodge, {100, 60, 30}, 700},
    {"Tool Age", "Carry the tribe's knowledge into a new age.", Type::Hearth, {300, 120, 80}, 1600},
}};
constexpr const TechDef& def(Tech t) { return kTechs[static_cast<size_t>(t)]; }

constexpr int fuelRoom(Type t) { return t == Type::Hearth ? 60 : 20; }   // armfuls of wood a fire holds

constexpr bool isHuman(Type t) { return def(t).kind == Kind::Human; }
constexpr bool isAnimal(Type t) { return def(t).kind == Kind::Animal; }
constexpr bool isMobile(Type t) { return isHuman(t) || isAnimal(t); }
constexpr bool isBuilding(Type t) { return def(t).kind == Kind::Building; }
constexpr bool isResource(Type t) { return def(t).kind == Kind::Resource; }

inline constexpr const char* kNames[] = {
    "Aru", "Bena", "Koro", "Isha", "Tavi", "Mungo", "Oru", "Sefa", "Dak", "Nuri", "Hale", "Yara", "Bruk", "Emi", "Goran", "Lune",
    "Tok", "Ansa", "Rukh", "Mika", "Ulla", "Vek", "Sorrel", "Ama", "Keth", "Ibi", "Horn", "Zuri", "Ott", "Fenna", "Jar", "Nema",
    "Ash", "Wila", "Gur", "Tamsin", "Eko", "Rowan", "Skar", "Oona", "Brin", "Kaya", "Dov", "Marra", "Pell", "Suri", "Thorn", "Vala",
    "Arn", "Bryn", "Cade", "Dara", "Esk", "Fia", "Garr", "Hesta", "Inka", "Joss", "Kell", "Liv", "Moss", "Nild", "Orla", "Pike",
    "Quill", "Reva", "Sten", "Tove", "Una", "Varg", "Wren", "Yric", "Zel", "Birk", "Cora", "Dunn", "Elva", "Finn", "Greta", "Hob",
    "Ilse", "Jorn", "Kestrel", "Lark", "Mab", "Nock", "Olin", "Petra", "Runa", "Sigg", "Tarn", "Ursa"};
constexpr int kNameCount = static_cast<int>(sizeof(kNames) / sizeof(kNames[0]));

// Gathering happens in strokes, so what the player sees is exactly what the economy does:
// a stroke lasts `cycle` ticks and pays out on tick `strike`.
struct Stroke {
    int cycle, strike, yield;
};
constexpr Stroke strokeFor(Type t) {
    switch (t) {
        case Type::Tree: return {26, 15, 1};
        case Type::BerryBush: return {26, 16, 1};
        case Type::Flint: return {30, 17, 1};
        case Type::Shoal: return {90, 52, 5};
        case Type::Carcass: return {18, 10, 1};
        default: return {20, 10, 0};
    }
}
constexpr int kFellStrokes = 9;    // blows before a tree comes down
constexpr int kFallTicks = 34;     // how long it takes to hit the ground

}  // namespace sim
