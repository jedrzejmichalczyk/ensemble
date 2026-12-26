// What the two halves of the interface share: hud.cpp listens and gives orders, hud_draw.cpp paints.
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include "engine/glyphs.h"
#include "engine/host.h"
#include "game/hud.h"

namespace game {
using namespace sim;
using engine::Font, engine::Ui;
using glm::vec2, glm::vec3, glm::vec4;

inline const vec4 kBone{0.93f, 0.87f, 0.73f, 1}, kDim{0.66f, 0.59f, 0.48f, 1}, kOchre{0.86f, 0.60f, 0.24f, 1}, kRed{0.86f, 0.27f, 0.16f, 1},
    kMoss{0.55f, 0.68f, 0.30f, 1}, kBlue{0.52f, 0.72f, 0.92f, 1}, kShade{0.04f, 0.03f, 0.02f, 0.85f};

enum class Act : uint8_t { Panel, Button, Person, Message, Minimap, CancelJob, Resume, Quit, Continue, Save, Load, Sound, Scenes, Wheel, Winters, NewValley, Newest, Crossing, Again, Morning, Wall, Kin, Life, ToMeet, Goer, Wed, Elders, Party };
struct Region {
    vec2 pos, size;
    Act act = Act::Panel;
    uint32_t arg = 0;
    bool has(vec2 p) const { return p.x >= pos.x && p.y >= pos.y && p.x < pos.x + size.x && p.y < pos.y + size.y; }
};
enum class Ending : uint8_t { None, Victory, Defeat, Arrived, Endured };

// The bar at the bottom, from left to right: the portrait, what there is to say about them, the commands, the map. At 1080 lines.
constexpr float kBar = 250, kSitterWide = 236, kSitterHigh = 282, kWords = 412, kCard = 332, kMap = 368;
constexpr vec2 kPicture{188, 206}, kPictureAt{24, 20};          // within the slab of the portrait

inline vec2 flat(sim::Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }
inline sim::Vec2 exact(vec2 v) { return {Fixed::fromRaw(static_cast<int64_t>(v.x * 65536)), Fixed::fromRaw(static_cast<int64_t>(v.y * 65536))}; }

inline std::string lower(const char* s) {
    std::string out = s;
    out[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[0])));
    return out;
}

inline int glyphOf(const World& w, const Entity& e) {
    switch (e.type) {
        case Type::Gatherer: return w.child(e) ? engine::GlChild : engine::GlGatherer;
        case Type::Hunter: return engine::GlHunter;
        case Type::Deer: return engine::GlDeer;
        case Type::Wolf: return engine::GlWolf;
        case Type::Lion: return engine::GlWolf;
        case Type::Bear: return engine::GlBear;
        case Type::Mammoth: return engine::GlMammoth;
        case Type::Seal: return engine::GlSeal;
        case Type::Carcass: return engine::GlRaw;
        case Type::Grave: return engine::GlGrief;
        case Type::Tree: return engine::GlWood;
        case Type::BerryBush: return engine::GlFood;
        case Type::Flint: case Type::Boulder: return engine::GlStone;
        case Type::TallStone: case Type::OldTree: case Type::Spring: return engine::GlHand;
        case Type::Shoal: return engine::GlFish;
        case Type::Reeds: return engine::GlRoot;
        case Type::Hazel: return engine::GlNut;
        case Type::Snare: return engine::GlSnare;
        case Type::Hearth: return engine::GlFire;
        case Type::Hut: case Type::Cave: return engine::GlHut;
        case Type::DryingRack: return engine::GlRack;
        case Type::Stockpile: return engine::GlStockpile;
        case Type::Lodge: return engine::GlLodge;
        case Type::Campfire: return engine::GlCampfire;
        case Type::HideFrame: return engine::GlFrame;
        case Type::Workshop: return engine::GlKnapping;
        case Type::Smokehouse: return engine::GlSmokehouse;
        case Type::BoneHouse: return engine::GlBoneHouse;
        case Type::SpiritPole: return engine::GlSpiritPole;
        case Type::StoragePit: return engine::GlStoragePit;
        case Type::TrapPit: return engine::GlTrapPit;
        case Type::RoastPit: return engine::GlRoastPit;
        case Type::EarthHouse: return engine::GlEarthHouse;
        case Type::Fence: return engine::GlFence;
        case Type::Palisade: return engine::GlPalisade;
        case Type::Gate: return engine::GlGate;
        case Type::Ditch: return engine::GlDitch;
        case Type::Level: return engine::GlLevel;
        default: return engine::GlSpiral;
    }
}
// What a thing brought home is, by where it came from.
inline int glyphOfGoods(Type from) {
    switch (from) {
        case Type::Tree: return engine::GlWood;
        case Type::Flint: return engine::GlStone;
        case Type::Carcass: return engine::GlRaw;
        case Type::Shoal: return engine::GlFish;
        case Type::Snare: return engine::GlSnare;
        case Type::Reeds: return engine::GlRoot;
        case Type::Hazel: return engine::GlNut;
        default: return engine::GlFood;
    }
}
inline const char* wordFor(Type from) {
    switch (from) {
        case Type::Tree: return "wood";
        case Type::Flint: return "flint";
        case Type::Carcass: return "meat";
        case Type::Shoal: return "fish";
        case Type::Snare: return "hare";
        case Type::Reeds: return "roots";
        case Type::Hazel: return "nuts";
        case Type::BerryBush: return "berries";
        default: return "food";
    }
}
inline int glyphOf(Tech t) {
    static constexpr int g[] = {engine::GlAxe, engine::GlBasket, engine::GlHook, engine::GlHides, engine::GlAtlatl, engine::GlToolAge,
                                engine::GlCoat, engine::GlBoot, engine::GlShield, engine::GlPick, engine::GlHarpoon, engine::GlFlute, engine::GlFigure, engine::GlRoot, engine::GlFat, engine::GlPalisade, engine::GlLamp};
    static_assert(std::size(g) == static_cast<size_t>(Tech::Count));
    return g[static_cast<size_t>(t)];
}

// Where this tribe is at home: at its fire, or where the elders say one could stay.
inline sim::Vec2 homeOf(const World& w, int player) { const Entity* fire = w.campOf(player); return fire ? fire->pos : sim::center(w.map().start[player]); }

// Put down by its two ends, or by two corners.
constexpr bool isDrawn(Type t) { return isLine(t) || t == Type::Level; }

inline std::string reason(Deny why, const Player& p, Cost c) {
    switch (why) {
        case Deny::Cost: {
            std::string s;
            auto need = [&](int have, int want, const char* what) {
                if (have < want) s += (s.empty() ? "Need " : ", ") + std::to_string(want - have) + " more " + what;
            };
            need(p.eats(), c.food, "food");
            need(p.wood, c.wood, "wood");
            need(p.stone, c.stone, "flint");
            need(p.parts.hide, c.parts.hide, "hides");
            need(p.parts.fur, c.parts.fur, "furs");
            need(p.parts.bone, c.parts.bone, "bones");
            need(p.parts.ivory, c.parts.ivory, "ivory");
            need(p.parts.fat, c.parts.fat, "fat");
            return s.empty() ? "Not enough to pay for it" : s;
        }
        case Deny::Stuck: return "They cannot get to it.";
        case Deny::Damp: return "Nothing dry enough to burn there.";
        case Deny::Pop: return p.popCap >= kMaxPop ? "Thirty are as many as one fire can hold together. Another roof changes nothing." : "No room to sleep. Raise a hide hut first.";
        case Deny::Place: return "It cannot be built there.";
        case Deny::People: return "No grown, healthy gatherer is free.";
        case Deny::Busy: return "Not possible just now.";
        case Deny::Afraid: return "They have lost heart and will not fight now. Send them away, or give them time.";
        case Deny::Scared: return "No hare comes here. Keep 6 steps from buildings and 4 from other snares.";
        case Deny::Enough: return "Eight snares and eight pits are all one tribe can look after.";
        case Deny::Know: return "Something else must be learned first.";
        case Deny::Far: return "Forest bars the way. They are taking a very long way round.";
        case Deny::Den: return "Something lives in that cave. Drive it out first.";
        case Deny::Bare: return "Nothing to gather there at this time of year.";
        case Deny::Untold: return "Everything worth telling is on the wall already.";
        case Deny::Late: return "Too late for this evening.";
        case Deny::Frozen: return "The ground is frozen hard: digging takes four times as long. A fire close by would thaw it.";
        case Deny::Parents: return "Every mother has a small one in her arms, or no couple is young enough. Close relatives do not marry: partners come from the neighbours, at the meeting in spring and in autumn.";
        case Deny::TooSoon: return "First we have to come through a winter here. Then we know what the next one asks of us.";
        case Deny::TooLate: return "The year is too far gone. We set out in the thaw or in summer, or not at all.";
        case Deny::Helpless: return "Somebody lies there who cannot walk, or a child is ill. We leave nobody behind.";
        case Deny::Unknown: return "We do not know where others live. Send a hunter to look, or wait for a clear morning.";
        case Deny::Turn: return "They have given us somebody already. Now it is our turn.";
        case Deny::Few: return "They are so few that they cannot spare anybody.";
        case Deny::Shut: return "It would close the last way out between the houses. Leave a gap.";
        case Deny::Child: return "Children gather plants and look after the snares. Everything else is kept away from them.";
        case Deny::Early: return "There is no meeting yet. Say who goes on the day before, or on the day itself.";
        case Deny::Last: return "It is our only hearth. Without it there is no camp.";
        case Deny::Rock: return "Nobody takes down a mountain.";
        case Deny::NoFire: return "Only a fire helps against the cold, and none is burning. Light one beside them.";
        case Deny::Common: return "Nobody builds where the tribes meet.";
        case Deny::Nobody: return "Everybody here has a partner, or is too young or too old.";
        case Deny::None: break;
    }
    return "";
}

// Of the two who ask to live together, why this one cannot be the one who moves. It sounds different when it is one of ours.
inline std::string whyNotWed(const World& w, Id mover, int me) {
    const Deny why = w.canWed(mover);
    const Entity* who = w.find(mover);
    if (who && who->owner == me && why == Deny::Few) return "We are too few to spare anybody.";
    if (who && who->owner == me && why == Deny::Turn) return "One of ours has gone to them already. Now it is their turn.";
    return reason(why, w.player(me), {});
}

// How the other tribe thinks of us.
inline const char* mood(const World& w, int me) {
    const Player& them = w.player(3 - me);
    return them.friends ? "They are our friends and will not raid us." : them.regard <= -40 ? "They hate us." : them.regard < 0 ? "They bear us a grudge." : them.regard >= 15 ? "They begin to trust us." : "They are strangers to us.";
}

// The figure that stands for a deed, on the wall and in the light of the fire.
inline int glyphOf(const Deed& d) {
    switch (d.kind) {
        case Deed::Kill: case Deed::Spitted:
            return d.type == Type::Mammoth ? engine::GlMammoth : d.type == Type::Bear ? engine::GlBear : d.type == Type::Deer ? engine::GlDeer : d.type == Type::Seal ? engine::GlSeal : engine::GlWolf;
        case Deed::Death: return engine::GlHandPrint2;
        case Deed::Pit: return engine::GlTrapPit;
        case Deed::Robbed: case Deed::Caught: return engine::GlAttack;
        case Deed::Loot: return engine::GlHunt;
        case Deed::Winter: return engine::GlSnow;
        case Deed::Famine: return engine::GlBison;
        case Deed::ToolAge: return engine::GlToolAge;
        case Deed::Cave: return engine::GlHand;
        case Deed::Joined: return engine::GlPeople;
        case Deed::Friends: return engine::GlBeads;
        case Deed::Buried: return engine::GlGrief;
        case Deed::Born: return engine::GlChild;
        case Deed::North: return engine::GlNorth;
    }
    return engine::GlSpiral;
}

inline std::string upper(std::string s) { if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0]))); return s; }

// What they are like. Nothing comes of it, but it is good to know with whom one is dealing.
inline const char* wayOf(const Entity& e, bool child) {
    static constexpr const char* kYoung[] = {"Asks why.", "Collects feathers.", "Wants to be a wolf.", "Is not tired at all.", "Has lost two teeth and is proud of it.", "Throws stones at the lake until it gives up."};
    static constexpr const char* kOld[] = {"Has seen more winters than anyone.", "Remembers the great cold.", "Walks slowly and arrives first.", "Knew this valley when the lake was larger.", "Has a story for that as well."};
    static constexpr const char* kGrown[] = {"Quick to laugh.", "Speaks little, sees much.", "Hums at work.", "Afraid of owls, and says so.", "Never lost a trail, or an argument.", "Knows every bird by its call.", "Gives away the best piece.",
                                             "Sleeps badly when the moon is full.", "Was born in a snowstorm.", "Counts everything twice.", "Talks to the fire.", "Can whistle on a blade of grass.", "Once outran a boar.", "Carries a stone from the old valley.",
                                             "Has never seen the sea, but dreams of it.", "Walks in front when it is dark.", "Remembers who owes whom.", "Keeps the children from the river.", "Makes the smallest stitches in the tribe.", "Smells rain a day ahead.",
                                             "Laughs at thunder.", "Cannot sit still.", "Tells the one about the bear too often.", "Sings when nobody listens."};
    const auto one = [&](const auto& lines) { return lines[static_cast<size_t>(engine::hash01(e.seed * 3u + 71) * static_cast<float>(std::size(lines))) % std::size(lines)]; };
    return child ? one(kYoung) : elder(e, false) ? one(kOld) : one(kGrown);
}

// What they are known for, if anybody still tells of it.
inline std::string fameOf(const World& w, const Entity& e) {
    const Deed* best = nullptr;
    const auto weighs = [](const Deed& d) { return d.type == Type::Mammoth ? 5 : d.type == Type::Bear ? 4 : d.type == Type::Lion ? 3 : d.kind == Deed::Kill || d.kind == Deed::Spitted ? 1 : 2; };
    for (const Deed& d : w.player(e.owner).deeds)
        if (d.who == e.name && (d.kind == Deed::Kill || d.kind == Deed::Spitted || d.kind == Deed::Caught || d.kind == Deed::Joined || d.kind == Deed::Born) && (!best || weighs(d) > weighs(*best))) best = &d;
    if (!best) return "";
    if (best->kind == Deed::Caught) return "who caught the thief";
    if (best->kind == Deed::Joined) return "who came from another fire";
    if (best->kind == Deed::Born) return "the first one born here";
    return best->type == Type::Mammoth ? "slayer of mammoths" : best->type == Type::Bear ? "slayer of bears" : best->type == Type::Lion ? "slayer of lions" : best->type == Type::Wolf ? "slayer of wolves" : "";
}

// Where the tribe is: in the mountains the weather at home says little.
inline sim::Vec2 middleOf(const World& w, int player) {
    sim::Vec2 sum;
    int n = 0;
    for (const Entity& e : w.entities()) if (e.type != Type::None && e.owner == player && isHuman(e.type)) { sum += e.pos; ++n; }
    return n ? sum * (Fixed(1) / n) : sim::center(w.map().start[player]);
}

struct Hud::State {
    std::vector<Region> regions;    // what was drawn last, topmost last
    float shelf = 0;                // how far the list of stores reaches to the right
    vec2 screen{1600, 900};
    float s = 1;                    // UI scale
    float time = 0;
    bool buildMenu = false, digMenu = false, wayMenu = false, pauseMenu = false, toolAge = false, title = false, elders = false, wall = false, kin = false, canContinue = false;
    enum class Talk : uint8_t { None, Invited, Asked, Over } talk = Talk::None;     // of the meeting, see drawTalk
    bool invited = false;           // ... and it waits for a quiet moment
    bool over = false;              // ... and so does what became of it, but not beyond `overBy`
    uint32_t overBy = 0;
    int meetingOn = 0;              // the last one that was spoken of: twice its day, and one more while it lasts
    std::vector<Id> goers;          // who may go there
    uint32_t asked = 0;             // about which two they have been asked: Meeting::until
    int chosen = -1;                // whose life is told, a place in Player::lives
    Type placing = Type::None;
    Id carried;                                         // ... if it is not new: the campfire that is to burn there
    bool drawing = false, held = false;                 // a line or an area, the button still down; it begins at ...
    vec2 drawnFrom{0};
    void putAway() { placing = Type::None; carried = {}; drawing = buildMenu = digMenu = wayMenu = false; }
    Ending ending = Ending::None;
    bool endingDismissed = false;
    float saidAt = -1;                                  // when the last word began, on the clock below
    uint32_t dream = 0, quiet = 0;  // ticks the whole tribe has slept; after bad news no night flies past before `quiet`
    // input
    bool mouseInside = false, shift = false, panning = false, mapDrag = false;
    bool arrows[4] = {};            // left, right, up, down
    int lastGroup = -1;
    Uint64 fingersAt = 0;             // when they last slid over a touchpad
    Uint64 lastGroupAt = 0;
    uint32_t nextIdle = 0;
    // playing without a mouse: a ring in the middle of the picture points, the arrows carry it over the land
    bool keys = false, help = false;
    std::vector<Region> choices;    // of the open menu, in reading order
    size_t focus = 0;
    Uint64 lastPick = 0;
    Type leapt = Type::None;
    std::vector<Id> visited;
    Id locked;                      // what N pointed to: it stays the aim, whatever stands before it, until the ring moves on
    vec2 lockedAt{0};
    int explain = -1;               // command whose price is being read out ...
    float explainFor = 0;           // ... for this many seconds more
    struct Gain { sim::Vec2 at; std::string text; int glyph; float age = 0; };
    std::array<int, 7> larder{};    // what was in store a tick ago: cooked, berries, roots, nuts, dried, fat, raw
    std::vector<Gain> gains;        // what has just been brought in, floating over the store
    struct Touch { vec2 pos, size; bool refused; float age = 0; };
    std::vector<Touch> touches;     // what has just been pressed
    size_t heard = 0;               // so many of the world's events were answered when they came of an order: see Hud::answer
    uint32_t robbed = 0;            // when thieves were last at a store of ours, and where
    vec2 robbedAt{0};
    // Of the wall that is selected: how one gets round it.
    struct { Id wall; uint32_t at = 0; std::optional<std::vector<Tile>> way; } round;
    // What is said once, when it first matters.
    enum Lesson { Raw = 1, Racks = 2, Autumn = 4, Lean = 8, Marrow = 16 };
    int taught = 0;
    bool first(Lesson l) { const bool is = !(taught & l); taught |= l; return is; }
    Season season = Season::Summer;
    // news
    std::map<uint64_t, uint32_t> said;  // rate limiting: what -> tick
    bool hasAlert = false, night = false, winter = false, polar = false, clockKnown = false;
    vec2 alert{0};
    // hints, each gone once followed
    std::vector<Id> were;                               // chosen a moment ago
    bool again = false, told = false, inAnger = false;  // clicked once more, given an order, sent to fight
    Id pestered;                                        // who has been clicked on over and over, how often and when last
    int pesters = 0, wordsSaid = 0;
    double pesteredAt = 0;
    bool knowsSelect = false, knowsOrder = false, knowsBuild = false;

    const Region* at(vec2 p) const {
        for (auto it = regions.rbegin(); it != regions.rend(); ++it)
            if (it->has(p)) return &*it;
        return nullptr;
    }
    bool modal() const { return title || elders || talk != Talk::None || wall || pauseMenu || help || toolAge || (ending != Ending::None && !endingDismissed); }
};

}  // namespace game
