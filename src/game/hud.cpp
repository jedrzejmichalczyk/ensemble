// Controls follow Age of Empires: select with the left button, order with the right. The screen is
// painted afresh every frame and remembers what it drew, so that clicks on it never reach the world.
#include "game/hud.h"
#include <algorithm>
#include <cmath>
#include <map>
#include "engine/glyphs.h"

namespace game {
using namespace sim;
using engine::Font, engine::Ui;
using glm::vec2, glm::vec3, glm::vec4;

namespace {

const vec4 kBone{0.93f, 0.87f, 0.73f, 1}, kDim{0.66f, 0.59f, 0.48f, 1}, kOchre{0.86f, 0.60f, 0.24f, 1}, kRed{0.86f, 0.27f, 0.16f, 1},
    kMoss{0.55f, 0.68f, 0.30f, 1}, kBlue{0.52f, 0.72f, 0.92f, 1}, kShade{0.04f, 0.03f, 0.02f, 0.85f};

enum class Act : uint8_t { Panel, Button, Person, Message, Minimap, CancelJob, Resume, Quit, Continue, Save, Load, Sound, NewValley, Newest };
struct Region {
    vec2 pos, size;
    Act act = Act::Panel;
    uint32_t arg = 0;
    bool has(vec2 p) const { return p.x >= pos.x && p.y >= pos.y && p.x < pos.x + size.x && p.y < pos.y + size.y; }
};
enum class Ending : uint8_t { None, Victory, Defeat };

vec2 flat(sim::Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }
sim::Vec2 exact(vec2 v) { return {Fixed::fromRaw(static_cast<int64_t>(v.x * 65536)), Fixed::fromRaw(static_cast<int64_t>(v.y * 65536))}; }

void write(Ui& ui, std::string_view s, vec2 at, float px, vec4 color, Font f = Font::Body) {
    const float off = std::max(1.0f, px / 18);
    ui.text(s, at + off, px, {kShade.r, kShade.g, kShade.b, kShade.a * color.a}, f);
    ui.text(s, at, px, color, f);
}
void centred(Ui& ui, std::string_view s, vec2 at, float px, vec4 color, Font f = Font::Body) {
    write(ui, s, {at.x - ui.textWidth(s, px, f) / 2, at.y}, px, color, f);
}
// Word wrap; returns the baseline below the last line.
float paragraph(Ui& ui, const std::string& s, vec2 at, float width, float px, vec4 color) {
    std::string line;
    for (size_t i = 0; i <= s.size();) {
        size_t end = s.find(' ', i);
        if (end == std::string::npos) end = s.size();
        const std::string word = s.substr(i, end - i), longer = line.empty() ? word : line + ' ' + word;
        if (!line.empty() && ui.textWidth(longer, px) > width) {
            write(ui, line, at, px, color);
            at.y += px * 1.1f;
            line = word;
        } else line = longer;
        i = end + 1;
    }
    write(ui, line, at, px, color);
    return at.y + px * 1.1f;
}
void bar(Ui& ui, vec2 at, vec2 size, float part, vec4 color) {
    ui.rect(at, size, {0.05f, 0.03f, 0.02f, 0.8f});
    const float in = std::min(2.0f, size.y * 0.2f);
    ui.rect(at + in, {(size.x - 2 * in) * std::clamp(part, 0.0f, 1.0f), size.y - 2 * in}, color);
}
std::string clock(int ticks) {
    const int s = (ticks + kTicksPerSecond - 1) / kTicksPerSecond;
    return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
}
std::string lower(const char* s) {
    std::string out = s;
    out[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[0])));
    return out;
}

int glyphOf(const World& w, const Entity& e) {
    switch (e.type) {
        case Type::Gatherer: return w.child(e) ? engine::GlChild : engine::GlGatherer;
        case Type::Hunter: return engine::GlHunter;
        case Type::Deer: return engine::GlDeer;
        case Type::Wolf: return engine::GlWolf;
        case Type::Lion: return engine::GlWolf;
        case Type::Bear: return engine::GlBear;
        case Type::Mammoth: return engine::GlMammoth;
        case Type::Carcass: return engine::GlRaw;
        case Type::Grave: return engine::GlGrief;
        case Type::Tree: return engine::GlWood;
        case Type::BerryBush: return engine::GlFood;
        case Type::Flint: case Type::Boulder: return engine::GlStone;
        case Type::Shoal: return engine::GlFish;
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
        default: return engine::GlSpiral;
    }
}
int glyphOf(Tech t) {
    static constexpr int g[] = {engine::GlAxe, engine::GlBasket, engine::GlHook, engine::GlHides, engine::GlAtlatl, engine::GlToolAge,
                                engine::GlCoat, engine::GlBoot, engine::GlShield, engine::GlPick, engine::GlHarpoon, engine::GlFlute, engine::GlFigure};
    return g[static_cast<size_t>(t)];
}

std::string nameOf(const World& w, Id id) {
    const Entity* e = w.find(id);
    return e ? kNames[e->name] : "Someone";
}

std::string goods(Type sign) { return sign == Type::Tree ? " wood" : sign == Type::Flint ? " flint" : " food"; }

std::string doing(const World& w, const Entity& e) {
    const Entity* t = w.find(e.target);
    const bool walking = e.work == Work::None;
    switch (e.task) {
        case Task::Idle: return e.type == Type::Hunter ? "Keeping watch" : "Waiting to be told";
        case Task::Move: return e.aggressive ? "Advancing, spear ready" : "Walking";
        case Task::Gather:
            switch (t ? t->type : e.lastWork) {
                case Type::Tree: return walking ? "Off to fell a tree" : t && t->felled() ? "Cutting up the fallen trunk" : "Felling a tree";
                case Type::BerryBush: return walking ? "Off to pick berries" : "Picking berries";
                case Type::Flint: return walking ? "Off to the flint" : "Knapping flint";
                case Type::Shoal: return walking ? "Wading out to fish" : "Waiting for a fish";
                case Type::Carcass: return walking ? "Off to the kill" : "Cutting meat";
                default: return "Looking for work";
            }
        case Task::Return: if (e.hasLoot()) return "Running home with the loot"; return e.cargoRes == Res::Wood ? "Hauling wood home" : e.cargoRes == Res::Stone ? "Hauling flint home" : "Carrying food home";
        case Task::Build:
            if (!t) return "Building";
            if (t->type == Type::Cave) return "Moving into the cave";
            return std::string(t->built() ? "Mending the " : "Building the ") + lower(def(t->type).name);
        case Task::Attack: return t && isAnimal(t->type) ? "Hunting a " + lower(def(t->type).name) : t && isBuilding(t->type) ? (e.work == Work::Swing ? "Plundering their stores" : "Tearing down the " + lower(def(t->type).name)) : "Fighting";
        case Task::Flee: return "Running for it";
        case Task::Warm: return "Warming up by the fire";
        case Task::Rest: return e.sick ? "Ill, resting" : e.hp * 10 < def(e.type).hp * 9 ? "Wounded, resting" : "Resting";
        case Task::Tend: return (t && !t->downed() ? "Watching over " : "Saving ") + (t ? std::string(kNames[t->name]) : "a friend");
        case Task::Learn: return "Learning the spear";
        case Task::Push: return walking ? "Off to the boulder" : "Heaving at the boulder";
        case Task::Kindle: return walking ? "Carrying an ember" : "Laying a fire in the grass";
        case Task::Down: return "Bleeding. Send someone to help";
    }
    return "";
}

// How a living person is faring, as one colour.
vec4 stateTint(const Entity& e, float time) {
    if (e.downed()) return glm::mix(kRed, vec4(0.45f, 0.05f, 0.02f, 1), 0.5f + 0.5f * std::sin(time * 8));
    if (e.sick) return kMoss;
    if (e.warmth < 350) return kBlue;
    return e.hp * 5 < def(e.type).hp * 2 ? kRed : kOchre;
}

std::string reason(Deny why, const Player& p, Cost c) {
    switch (why) {
        case Deny::Cost: {
            std::string s;
            auto need = [&](int have, int want, const char* what) {
                if (have < want) s += (s.empty() ? "Need " : ", ") + std::to_string(want - have) + " more " + what;
            };
            need(p.food, c.food, "food");
            need(p.wood, c.wood, "wood");
            need(p.stone, c.stone, "stone");
            need(p.parts.hide, c.parts.hide, "hides");
            need(p.parts.fur, c.parts.fur, "furs");
            need(p.parts.bone, c.parts.bone, "bones");
            need(p.parts.ivory, c.parts.ivory, "ivory");
            return s.empty() ? "Not enough to pay for it" : s;
        }
        case Deny::Stuck: return "They cannot get to it.";
        case Deny::Damp: return "Nothing dry enough to burn there.";
        case Deny::Pop: return "No room to sleep. Raise a hide hut first.";
        case Deny::Place: return "It cannot be built there.";
        case Deny::People: return "No grown, healthy gatherer is free.";
        case Deny::Busy: return "Not possible just now.";
        case Deny::Know: return "Something else must be learned first.";
        case Deny::Far: return "Forest bars the way. They are taking a very long way round.";
        case Deny::Den: return "Something lives in that cave. Drive it out first.";
        case Deny::Bare: return "The bushes are bare in winter. Hunt or fish.";
        case Deny::None: break;
    }
    return "";
}

}  // namespace

#ifdef __APPLE__   // F keys are out of reach on a Mac without fn
constexpr const char *kSaveLabel = "Save  (Cmd S)", *kLoadLabel = "Load  (Cmd O)";
#else
constexpr const char *kSaveLabel = "Save  (F5)", *kLoadLabel = "Load  (F9)";
#endif

struct Hud::State {
    std::vector<Region> regions;    // what was drawn last, topmost last
    vec2 screen{1600, 900};
    float s = 1;                    // UI scale
    float time = 0;
    bool buildMenu = false, pauseMenu = false, toolAge = false, title = false, canContinue = false;
    Type placing = Type::None;
    Ending ending = Ending::None;
    bool endingDismissed = false;
    // input
    bool mouseInside = false, shift = false, panning = false, mapDrag = false;
    bool arrows[4] = {};            // left, right, up, down
    int lastGroup = -1;
    [[maybe_unused]] float trackpad = -99;   // when fingers last slid over one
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
    // news
    std::map<uint64_t, uint32_t> said;  // rate limiting: what -> tick
    bool hasAlert = false, night = false, winter = false, clockKnown = false;
    vec2 alert{0};
    // hints, each gone once followed
    bool knowsSelect = false, knowsOrder = false, knowsBuild = false;

    const Region* at(vec2 p) const {
        for (auto it = regions.rbegin(); it != regions.rend(); ++it)
            if (it->has(p)) return &*it;
        return nullptr;
    }
    bool modal() const { return title || pauseMenu || help || toolAge || (ending != Ending::None && !endingDismissed); }
};

Hud::Hud(int player) : me_(player), state_(std::make_shared<State>()) { view_.player = player; }

void Hud::showTitle(bool canContinue) {
    state_->title = paused = true;
    state_->canContinue = canContinue;
}
bool Hud::onTitle() const { return state_->title; }
void Hud::note(const World& w, const char* text) { say(w, text, kDim); }

// --- news -------------------------------------------------------------------------------------

void Hud::say(const World& w, std::string text, vec4 color, const sim::Vec2* at, bool grave) {
    Message m{std::move(text), 0, color, at != nullptr, at ? flat(*at) : vec2(0), w.now(), grave};
    messages_.push_back(std::move(m));
    while (messages_.size() > 5) {
        const auto it = std::find_if(messages_.begin(), messages_.end(), [](const Message& x) { return !x.grave; });
        messages_.erase(it == messages_.end() ? messages_.begin() : it);
    }
}

void Hud::onTick(const World& w) {
    State& st = *state_;
    std::erase_if(messages_, [&](const Message& m) { return w.now() - m.tick > (m.grave ? 40u : 25u) * kTicksPerSecond; });
    // At most one line of a kind (about one thing) in any stretch of `seconds`.
    auto fresh = [&](Event::Kind k, uint32_t about, int seconds) {
        const uint64_t key = static_cast<uint64_t>(k) << 32 | about;
        const auto it = st.said.find(key);
        if (it != st.said.end() && w.now() - it->second < static_cast<uint32_t>(seconds * kTicksPerSecond)) return false;
        st.said[key] = w.now();
        return true;
    };
    auto alarm = [&](const Event& e) {
        st.hasAlert = true;
        st.alert = flat(e.at);
    };
    const sim::Vec2 home = sim::center(w.map().start[me_]);
    for (const Event& e : w.events()) {
        if (e.kind == Event::PlayerFallen) {
            if (st.ending == Ending::None) st.ending = e.player == me_ ? Ending::Defeat : Ending::Victory;
            continue;
        }
        if (e.player != me_) continue;
        const std::string name = nameOf(w, e.target);
        switch (e.kind) {
            case Event::Born: say(w, nameOf(w, e.target) + " is born", kMoss, &e.at); break;
            case Event::Grown: say(w, name + " is grown", kMoss, &e.at); break;
            case Event::Trained: say(w, nameOf(w, e.who) + " has taken up the spear", kOchre, &e.at); break;
            case Event::Downed: alarm(e); say(w, name + (e.value ? " collapses from hunger! Bring food." : e.cause == Cause::Trunk ? " is struck by a falling tree! Hurry." : e.cause == Cause::Rock ? " is struck by a boulder! Hurry." : e.cause == Cause::Fire ? " is burnt! Hurry." : " has fallen! Hurry."), kRed, &e.at); break;
            case Event::Saved: say(w, name + " is saved", kMoss, &e.at); break;
            case Event::Death:
                if (isHuman(e.type)) {
                    alarm(e);
                    say(w, std::string(kNames[e.value]) + " is dead. The tribe mourns.", kBone, &e.at, true);
                } else if (isBuilding(e.type)) {
                    alarm(e);
                    say(w, "The " + lower(def(e.type).name) + (e.type == Type::Cave ? " is lost" : " is destroyed"), kRed, &e.at);
                }
                break;
            case Event::Sick: if (fresh(e.kind, e.target.v, 40)) { alarm(e); say(w, name + (w.find(e.target) && w.child(*w.find(e.target)) ? ", a child, has a fever. Send a grown-up to sit with them." : " is ill"), kMoss, &e.at); } break;
            case Event::Freezing:
                if (fresh(e.kind, 0, 15) && fresh(e.kind, e.target.v, 60)) { alarm(e); say(w, name + " is freezing", kBlue, &e.at); }
                break;
            case Event::FireOut: if (fresh(e.kind, e.who.v, 20)) { alarm(e); say(w, "A fire has gone out. It needs wood.", kRed, &e.at); } break;
            case Event::FireLit: if (fresh(e.kind, e.who.v, 40)) say(w, "The fire burns again", kOchre, &e.at); break;
            case Event::Hungry:
                say(w, e.value > 1 ? "Hungry again. People are wasting away: bring food!" : "Not enough food. The tribe goes hungry.", kRed);
                break;
            case Event::LowFire: alarm(e); say(w, w.player(me_).parts.bone ? "No wood left. Soon the fire will burn our bones." : "No wood left. The fire is burning down.", kRed, &e.at); break;
            case Event::NoWork:
                if (fresh(e.kind, static_cast<uint32_t>(e.type), 30))
                    say(w, name + " finds no more " + (e.type == Type::BerryBush ? "berries" : e.type == Type::Tree ? "trees" : e.type == Type::Flint ? "flint" : e.type == Type::Shoal ? "fish" : "meat") + " nearby", kDim, &e.at);
                break;
            case Event::Meal: say(w, "The tribe shares its evening meal", kDim); break;
            case Event::Built: if (e.type == Type::Cave) say(w, "The cave is ours. Light a fire at its mouth.", kOchre, &e.at); else say(w, "The " + lower(def(e.type).name) + " is finished", kOchre, &e.at); break;
            case Event::Researched:
                say(w, std::string(def(e.tech).name) + " learned", kOchre, &e.at);
                if (e.tech == Tech::ToolAge) {
                    st.toolAge = true;
                    paused = true;
                }
                break;
            case Event::Strangers:
                alarm(e);
                say(w, "Smoke to the " + std::string(bearing(home, e.at)) + "! " + std::to_string(e.value) + " strangers have made camp.", kRed, &e.at);
                break;
            case Event::Robbed:
                alarm(e);
                if (fresh(e.kind, 0, 10)) say(w, "They are plundering our " + lower(def(w.find(e.target) ? w.find(e.target)->type : Type::Hearth).name) + "! Stop the thieves.", kRed, &e.at);
                break;
            case Event::Recovered: say(w, "A thief is down. " + std::to_string(e.value) + goods(e.type) + " recovered.", kMoss, &e.at); break;
            case Event::Looted: say(w, "Loot: " + std::to_string(e.value) + goods(e.type) + listed(e.parts) + " brought home", kOchre, &e.at); break;
            case Event::Stolen: say(w, "The raiders got away with " + std::to_string(e.value) + goods(e.type) + listed(e.parts) + ".", kRed); break;
            case Event::Spoiled: say(w, std::to_string(e.value) + " food has gone bad. More drying racks would keep more.", kOchre); break;
            case Event::Joined: say(w, name + ", a wanderer, has seen our fire and asks to stay.", kMoss, &e.at); break;
            case Event::Kindled: say(w, "The grass is alight. Mind the wind: it blows to the " + std::string(bearing({}, w.wind())) + ".", kOchre, &e.at); break;
            case Event::Lightning: say(w, "Lightning! The dry grass burns to the " + std::string(bearing(home, e.at)) + ".", kRed, &e.at); break;
            case Event::Wildfire: alarm(e); if (fresh(e.kind, 0, 30)) say(w, "The fire is coming close to our camp!", kRed, &e.at); break;
            case Event::Heaved: if (fresh(e.kind, e.target.v, 5)) say(w, "The boulder is loose!", kOchre, &e.at); break;
            case Event::Rockfall: say(w, "The thaw has loosened the crags. Rocks are coming down to the " + std::string(bearing(home, e.at)) + ".", kRed, &e.at); break;
            case Event::Rumour:
                say(w, "The elders remember: " + std::string(e.type == Type::Mammoth ? "mammoths graze to the " : e.type == Type::Hearth ? "other people keep a fire to the " : "there is a cave with a bear in it to the ") + bearing(home, e.at), kOchre, &e.at);
                break;
            case Event::UnderAttack:
                if (const Entity* t = w.find(e.target); t && fresh(e.kind, 0, 6) && fresh(e.kind, e.target.v, 20)) {
                    alarm(e);
                    say(w, (isHuman(t->type) ? std::string(kNames[t->name]) : "The " + lower(def(t->type).name)) + " is under attack!", kRed, &e.at);
                }
                break;
            case Event::Denied: if (fresh(e.kind, static_cast<uint32_t>(e.value), 2)) say(w, reason(static_cast<Deny>(e.value), w.player(me_), {}), kDim); break;
            default: break;
        }
    }
    if (st.clockKnown && w.night() && !st.night) say(w, "Night falls. Stay near the fire.", kBlue);
    if (w.day() % 6 == 3 && w.dayTick() == kDayTicks / 2) {
        const int meal = w.player(me_).pop * kWinterMeal;
        say(w, "Winter comes tomorrow. The bushes will be bare for two days; the tribe will need " + std::to_string(meal * 2) + " food.", kBlue);
    }
    if (st.clockKnown && w.winter() && !st.winter) say(w, "Winter has come. Keep the fires fed.", kBlue);
    st.night = w.night();
    st.winter = w.winter();
    st.clockKnown = true;
}

// --- selection and orders ---------------------------------------------------------------------

std::vector<Id> Hud::myPeople(const World& w) const {
    std::vector<Id> out;
    for (Id id : view_.selected)
        if (const Entity* e = w.find(id); e && e->owner == me_ && isHuman(e->type)) out.push_back(id);
    return out;
}

void Hud::order(Command::Kind kind, std::vector<Id> units, vec2 at, Id target) {
    Command c;
    c.kind = kind;
    c.player = static_cast<uint8_t>(me_);
    c.units = std::move(units);
    c.at = exact(at);
    c.target = target;
    commands_.push_back(std::move(c));
}

void Hud::centreOn(Camera& cam, const World& w, const std::vector<Id>& ids) const {
    vec2 sum(0);
    int n = 0;
    for (Id id : ids)
        if (const Entity* e = w.find(id)) { sum += flat(e->pos); ++n; }
    if (n) cam.target = sum / static_cast<float>(n);
}

namespace {

bool shown(const World& w, int me, const Entity& e) {
    const Tile t = tileOf(e.pos);
    const bool moves = isMobile(e.type) || e.type == Type::Carcass;
    return w.explored(me, t) && !(moves && e.owner != me && !w.visible(me, t));
}
// The screen segment that stands for a thing (foot to head) and how near a click must come to it.
struct Outline { vec2 foot, head; float reach; };
Outline outline(const World& w, const Scene& scene, const Camera& cam, const Entity& e) {
    float tall = 0.9f, wide = 0.5f;
    switch (e.type) {
        case Type::Gatherer: case Type::Hunter: tall = 1.1f; wide = 0.45f; if (e.downed()) tall = 0.3f; break;
        case Type::Tree: tall = e.felled() ? 0.3f : 3.4f; wide = 0.55f; break;
        case Type::Mammoth: tall = 1.6f; wide = 0.9f; break;
        case Type::Bear: case Type::Lion: tall = 0.8f; wide = 0.6f; break;
        case Type::Shoal: tall = 0.1f; wide = 0.7f; break;
        case Type::Boulder: tall = 0.9f; wide = 0.6f; break;
        case Type::BerryBush: case Type::Flint: tall = 0.5f; wide = 0.6f; break;
        case Type::Carcass: case Type::Grave: tall = 0.4f; break;
        default:
            if (isBuilding(e.type)) {
                wide = static_cast<float>(def(e.type).footprint) * 0.6f;
                tall = e.type == Type::Campfire ? 0.5f : e.type == Type::Cave ? 2.4f : 1.9f;
            }
            break;
    }
    const vec2 p = flat(e.type == Type::Tree ? e.workPos() : e.pos);
    const float y = std::max(scene.height(w, p), 0.0f);
    return {cam.toScreen({p.x, y + 0.1f, p.y}), cam.toScreen({p.x, y + tall, p.y}), wide * cam.pixelsPerUnit()};
}
vec2 groundAt(const World& w, const Scene& scene, const Camera& cam, vec2 px) {
    // Come down along the line of sight until it meets the land: mountains stand in front of what is behind them.
    vec3 p = cam.atHeight(px, 0);
    for (float y = 13; y > 0; y -= 0.12f) {
        const vec3 q = cam.atHeight(px, y);
        if (q.x < 0 || q.z < 0 || q.x >= Map::N || q.z >= Map::N || scene.height(w, {q.x, q.z}) < y) continue;
        p = q;
        break;
    }
    return glm::clamp(vec2(p.x, p.z), 0.0f, Map::N - 0.01f);
}

}  // namespace

Id Hud::pick(const World& w, const Scene& scene, const Camera& cam, vec2 at) const {
    if (state_->keys && state_->locked && at == cam.screen * 0.5f)
        if (const Entity* e = w.find(state_->locked); e && shown(w, me_, *e)) return e->id;
    Id best;
    float bestScore = 1;
    for (const Entity& e : w.entities()) {
        if (e.type == Type::None || !shown(w, me_, e)) continue;
        const Outline o = outline(w, scene, cam, e);
        const vec2 d = o.head - o.foot;
        const float k = std::clamp(glm::dot(at - o.foot, d) / std::max(glm::dot(d, d), 1.0f), 0.0f, 1.0f);
        float score = glm::distance(at, o.foot + d * k) / o.reach;
        if (score >= 1) continue;
        // People win over what they stand beside, and beasts over scenery.
        score *= isHuman(e.type) ? (e.owner == me_ ? 0.4f : 0.5f) : isAnimal(e.type) || e.type == Type::Carcass ? 0.6f : isBuilding(e.type) ? 0.9f : 0.8f;
        if (score < bestScore) { bestScore = score; best = e.id; }
    }
    return best;
}

void Hud::leftUp(const World& w, const Scene& scene, const Camera& cam) {
    State& st = *state_;
    std::vector<Id> found;
    if (glm::distance(mouse_, dragFrom_) < 6 * std::max(st.s, 1.0f)) {
        if (const Id id = pick(w, scene, cam, mouse_)) found.push_back(id);
    } else {
        const vec2 lo = glm::min(mouse_, dragFrom_), hi = glm::max(mouse_, dragFrom_);
        Id building;
        for (const Entity& e : w.entities()) {
            if (e.owner != me_ || (!isHuman(e.type) && !isBuilding(e.type))) continue;
            const Outline o = outline(w, scene, cam, e);
            const vec2 c = (o.foot + o.head) * 0.5f;
            if (c.x < lo.x || c.y < lo.y || c.x > hi.x || c.y > hi.y) continue;
            if (isHuman(e.type)) found.push_back(e.id);
            else building = e.id;
        }
        if (found.empty() && building) found.push_back(building);
    }
    if (!found.empty()) st.knowsSelect = true;
    if (!st.shift) {
        view_.selected = found;
        return;
    }
    // Shift adds to the band of people, or takes one out of it.
    auto mine = [&](Id id) { const Entity* e = w.find(id); return e && e->owner == me_ && isHuman(e->type); };
    if (std::any_of(found.begin(), found.end(), mine)) std::erase_if(view_.selected, [&](Id id) { return !mine(id); });
    for (Id id : found) {
        if (!mine(id)) continue;
        const auto it = std::find(view_.selected.begin(), view_.selected.end(), id);
        if (it == view_.selected.end()) view_.selected.push_back(id);
        else if (found.size() == 1) view_.selected.erase(it);
    }
}

void Hud::rightDown(const World& w, const Scene& scene, const Camera& cam) {
    State& st = *state_;
    if (st.placing != Type::None || attackMove_) {
        st.placing = Type::None;
        attackMove_ = false;
        return;
    }
    const Region* r = st.at(mouse_);
    if (r && r->act != Act::Minimap) return;
    Id target;
    vec2 at;
    if (r) {
        const float half = r->size.x / 2;
        const vec2 q = (mouse_ - r->pos - vec2(half, half / 2)) / vec2(half, half / 2);
        if (std::abs(q.x) + std::abs(q.y) > 1) return;
        at = vec2(q.y + 1 + q.x, q.y + 1 - q.x) * (Map::N / 2.0f);
    } else {
        target = pick(w, scene, cam, mouse_);
        at = groundAt(w, scene, cam, mouse_);
    }
    const Entity* t = w.find(target);
    if (t) at = flat(t->pos);
    const std::vector<Id> people = myPeople(w);
    if (!people.empty()) {
        if (t && !(people.size() == 1 && people[0] == target)) {
            order(Command::Target, people, at, target);
            st.knowsOrder |= isResource(t->type);
        } else order(Command::Move, people, at);
        view_.orderHostile = t && ((t->owner && t->owner != me_) || isAnimal(t->type));
    } else {
        std::vector<Id> buildings;
        for (Id id : view_.selected)
            if (const Entity* e = w.find(id); e && e->owner == me_ && isBuilding(e->type)) buildings.push_back(id);
        if (buildings.empty()) return;
        order(Command::Rally, buildings, at);
        view_.orderHostile = false;
    }
    view_.orderAt = {at.x, std::max(scene.height(w, at), 0.0f), at.y};
    view_.orderAge = 0;
}

void Hud::leftDown(const SDL_MouseButtonEvent& b, const World& w, const Scene& scene, Camera& cam) {
    State& st = *state_;
    if (st.help) { st.help = false; paused = st.pauseMenu || st.title; return; }
    if (const Region* r = st.at(mouse_)) {
        switch (r->act) {
            case Act::Button: if (r->arg < buttons_.size()) press(w, buttons_[r->arg]); break;
            case Act::Person: {
                const Id id{r->arg};
                if (st.shift) std::erase(view_.selected, id);
                else {
                    view_.selected = {id};
                    centreOn(cam, w, view_.selected);
                }
                break;
            }
            case Act::Message:
                if (r->arg < messages_.size() && messages_[r->arg].hasPlace) cam.target = messages_[r->arg].place;
                break;
            case Act::Minimap: {
                const float half = r->size.x / 2;
                const vec2 q = (mouse_ - r->pos - vec2(half, half / 2)) / vec2(half, half / 2);
                if (std::abs(q.x) + std::abs(q.y) > 1) break;
                const vec2 at = vec2(q.y + 1 + q.x, q.y + 1 - q.x) * (Map::N / 2.0f);
                if (attackMove_) {
                    if (const auto people = myPeople(w); !people.empty()) order(torch_ ? Command::Kindle : Command::AttackMove, people, at);
                    attackMove_ = false;
                } else {
                    cam.target = at;
                    st.mapDrag = true;
                }
                break;
            }
            case Act::CancelJob: order(Command::CancelJob, {Id{r->arg}}); break;
            case Act::Resume: st.pauseMenu = paused = false; break;
            case Act::Quit: quit = true; break;
            case Act::Continue:
                if (st.toolAge) st.toolAge = false;
                else st.endingDismissed = true;
                paused = false;
                break;
            case Act::Save: wish_ = Wish::Save; st.pauseMenu = paused = false; break;
            case Act::Load: wish_ = Wish::Load; break;
            case Act::Newest: wish_ = Wish::Continue; break;
            case Act::Sound: sound = !sound; break;
            case Act::NewValley:
                if (st.title) st.title = paused = false;     // it is already waiting behind the title
                else wish_ = Wish::NewValley;
                break;
            case Act::Panel: break;
        }
        return;
    }
    if (st.modal()) return;
    if (st.placing != Type::None) {
        std::vector<Id> builders;
        for (Id id : myPeople(w))
            if (w.find(id)->type == Type::Gatherer) builders.push_back(id);
        const vec2 at = site(w, groundAt(w, scene, cam, mouse_));
        const Cost cost = def(st.placing).cost;
        if (!w.player(me_).canPay(cost)) say(w, reason(Deny::Cost, w.player(me_), cost), kRed);
        else if (!w.canPlace(me_, st.placing, World::cornerFor(st.placing, exact(at)))) say(w, reason(Deny::Place, w.player(me_), cost), kRed);
        else if (!builders.empty()) {
            order(Command::Build, builders, at);
            commands_.back().type = st.placing;
            st.knowsBuild = true;
            if (!st.shift) st.placing = Type::None;
        }
        return;
    }
    if (attackMove_) {
        if (const auto people = myPeople(w); !people.empty()) {
            const vec2 at = groundAt(w, scene, cam, mouse_);
            order(torch_ ? Command::Kindle : Command::AttackMove, people, at);
            view_.orderAt = {at.x, std::max(scene.height(w, at), 0.0f), at.y};
            view_.orderAge = 0;
            view_.orderHostile = true;
        }
        attackMove_ = false;
        return;
    }
    if (b.clicks >= 2) {  // everyone of that kind on screen
        const Entity* first = w.find(pick(w, scene, cam, mouse_));
        if (first && first->owner == me_) {
            view_.selected.clear();
            for (const Entity& e : w.entities()) {
                if (e.type != first->type || e.owner != me_) continue;
                const vec2 p = outline(w, scene, cam, e).foot;
                if (p.x >= 0 && p.y >= 0 && p.x < cam.screen.x && p.y < cam.screen.y) view_.selected.push_back(e.id);
            }
            return;
        }
    }
    dragging_ = true;
    dragFrom_ = mouse_;
}

void Hud::press(const World& w, const Button& b) {
    State& st = *state_;
    if (b.state != Deny::None) {
        say(w, reason(b.state, w.player(me_), b.cost), kRed);
        return;
    }
    if (b.place != Type::None) {
        st.placing = b.place;
        st.buildMenu = false;
    } else if (b.hotkey == SDLK_B) st.buildMenu = true;
    else if (b.hotkey == SDLK_ESCAPE) st.buildMenu = false;
    else if (b.command.kind == Command::AttackMove || b.command.kind == Command::Kindle) {
        attackMove_ = true;
        torch_ = b.command.kind == Command::Kindle;
        st.placing = Type::None;
    } else commands_.push_back(b.command);
}

void Hud::key(const SDL_KeyboardEvent& k, const World& w, const Scene& scene, Camera& cam) {
    State& st = *state_;
    const SDL_Keycode c = k.key;
    if (k.repeat && c != SDLK_PERIOD && c != SDLK_COMMA) return;
    const bool cmd = k.mod & SDL_KMOD_GUI;
    if (st.help) { st.help = false; paused = st.pauseMenu || st.title; return; }
    if (c == SDLK_F1 || c == SDLK_SLASH || c == SDLK_QUESTION) { st.help = paused = true; return; }
    if (cmd && c == SDLK_F) {
        SDL_Event e{};
        e.key = k;
        if (SDL_Window* win = SDL_GetWindowFromEvent(&e)) SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
        return;
    }
    if (cmd && c == SDLK_S && !st.modal()) { wish_ = Wish::Save; return; }
    if (cmd && c == SDLK_O && !st.title) { wish_ = Wish::Load; return; }
    if (cmd && (c < SDLK_0 || c > SDLK_9)) return;   // the rest belongs to the system
    if (st.modal() && (c == SDLK_RETURN || c == SDLK_KP_ENTER || c == SDLK_SPACE)) {
        if (st.focus < st.choices.size()) {
            st.keys = true;
            mouse_ = st.choices[st.focus].pos + st.choices[st.focus].size * 0.5f;
            leftDown({}, w, scene, cam);
            st.focus = 0;
        }
        return;
    }
    if (c == SDLK_F11) {
        SDL_Event e{};
        e.key = k;
        if (SDL_Window* win = SDL_GetWindowFromEvent(&e)) SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
        return;
    }
    if (c == SDLK_M) { sound = !sound; return; }
    if (c == SDLK_F9 && !st.title) { wish_ = Wish::Load; return; }
    if (st.title || st.toolAge || (st.ending != Ending::None && !st.endingDismissed)) return;
    if (c == SDLK_ESCAPE) {
        if (st.pauseMenu) st.pauseMenu = paused = false;
        else if (st.placing != Type::None || attackMove_) { st.placing = Type::None; attackMove_ = false; }
        else if (st.buildMenu) st.buildMenu = false;
        else if (!view_.selected.empty()) view_.selected.clear();
        else st.pauseMenu = paused = true;
        return;
    }
    if (c == SDLK_F5) { wish_ = Wish::Save; return; }
    if (c == SDLK_P || c == SDLK_PAUSE) {
        paused = !paused;
        st.pauseMenu &= paused;
        return;
    }
    if (st.pauseMenu) return;
    if (c == SDLK_EQUALS || c == SDLK_PLUS || c == SDLK_KP_PLUS) { speed = std::min(speed * 2, 4); return; }
    if (c == SDLK_MINUS || c == SDLK_KP_MINUS) { speed = std::max(speed / 2, 1); return; }
    if (c >= SDLK_0 && c <= SDLK_9) {
        const int n = static_cast<int>(c - SDLK_0);
        if (k.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) {
            groups_[n] = view_.selected;
            return;
        }
        std::erase_if(groups_[n], [&](Id id) { return !w.find(id); });
        if (groups_[n].empty()) return;
        view_.selected = groups_[n];
        if (st.lastGroup == n && k.timestamp - st.lastGroupAt < 400'000'000) centreOn(cam, w, view_.selected);
        st.lastGroup = n;
        st.lastGroupAt = k.timestamp;
        return;
    }
    layoutButtons(w);  // what the keys mean depends on what is selected now
    for (const Button& b : buttons_)
        if (b.hotkey == c) {
            if (k.mod & SDL_KMOD_SHIFT) {  // only read what it does and costs
                st.explain = static_cast<int>(&b - buttons_.data());
                st.explainFor = 8;
            } else {
                st.explain = -1;
                press(w, b);
            }
            return;
        }
    if (c == SDLK_BACKSPACE) {
        if (st.hasAlert) cam.target = st.alert;
    } else if (c == SDLK_H) {
        for (const Entity& e : w.entities())
            if (e.type == Type::Hearth && e.owner == me_) {
                view_.selected = {e.id};
                cam.target = flat(e.pos);
                break;
            }
    } else if (c == SDLK_PERIOD || c == SDLK_COMMA) {
        std::vector<Id> idle;
        for (const Entity& e : w.entities())
            if (e.owner == me_ && isHuman(e.type) && e.task == Task::Idle && (c == SDLK_PERIOD || e.type == Type::Hunter)) idle.push_back(e.id);
        if (idle.empty()) return;
        view_.selected = {idle[st.nextIdle++ % idle.size()]};
        centreOn(cam, w, view_.selected);
    } else steer(k, w, scene, cam);
}

// Where the ring points: the middle of the picture, drawn a little towards whatever stands near it.
vec2 Hud::aim(const World& w, const Scene& scene, const Camera& cam) const {
    const State& st = *state_;
    const vec2 mid = cam.screen * 0.5f;
    if (st.locked) return mid;
    if (st.placing != Type::None || attackMove_ || pick(w, scene, cam, mid)) return mid;
    for (const float r : {14.0f, 28.0f, 42.0f})
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) * 0.5236f;
            const vec2 p = mid + vec2(std::cos(a), std::sin(a)) * r * st.s;
            if (pick(w, scene, cam, p)) return p;
        }
    return mid;
}

// N goes from one kind of useful thing to the next, nearest first; with shift, to the next one of the same kind.
void Hud::leapTo(const World& w, Camera& cam, bool same) {
    State& st = *state_;
    constexpr Type kinds[] = {Type::BerryBush, Type::Tree, Type::Flint, Type::Shoal, Type::Carcass, Type::Deer, Type::Cave, Type::Mammoth, Type::Boulder};
    constexpr size_t n = std::size(kinds);
    size_t at = n - 1;
    for (size_t i = 0; i < n; ++i) if (kinds[i] == st.leapt) at = i;
    vec2 from = cam.target;   // measured from home, or from the chosen people, so that turning the wheel does not wander off
    if (const std::vector<Id> people = myPeople(w); !people.empty() && !same) from = flat(w.find(people[0])->pos);
    for (size_t step = same ? 0 : 1; step <= n; ++step) {
        const Type kind = kinds[(at + step) % n];
        if (!same) st.visited.clear();
        const Entity* best = nullptr;
        for (const Entity& e : w.entities()) {
            if (e.type != kind || !shown(w, me_, e) || (kind == Type::Cave && e.owner)) continue;
            if (std::find(st.visited.begin(), st.visited.end(), e.id) != st.visited.end()) continue;
            if (!best || glm::distance(flat(e.pos), from) < glm::distance(flat(best->pos), from)) best = &e;
        }
        if (!best) {
            if (same) { st.visited.clear(); return; }
            continue;
        }
        st.leapt = kind;
        st.visited.push_back(best->id);
        st.locked = best->id;
        cam.target = st.lockedAt = flat(best->pos);
        return;
    }
}

// With the keys, a plan slides to the nearest ground that will take it.
vec2 Hud::site(const World& w, vec2 at) const {
    const State& st = *state_;
    if (!st.keys) return at;
    vec2 best = at;
    float nearest = 1e9f;
    for (int y = -5; y <= 5; ++y)
        for (int x = -5; x <= 5; ++x) {
            const vec2 d(static_cast<float>(x), static_cast<float>(y));
            if (glm::length(d) < nearest && w.canPlace(me_, st.placing, World::cornerFor(st.placing, exact(at + d)))) {
                nearest = glm::length(d);
                best = at + d;
            }
        }
    return best;
}

void Hud::steer(const SDL_KeyboardEvent& k, const World& w, const Scene& scene, Camera& cam) {
    State& st = *state_;
    const bool shift = k.mod & SDL_KMOD_SHIFT;
    auto point = [&] {
        st.keys = true;
        mouse_ = aim(w, scene, cam);
    };
    auto choose = [&] {
        point();
        SDL_MouseButtonEvent b{};
        b.clicks = k.timestamp - st.lastPick < 400'000'000 ? 2 : 1;
        st.lastPick = k.timestamp;
        leftDown(b, w, scene, cam);
        if (dragging_) {
            dragging_ = false;
            leftUp(w, scene, cam);
        }
    };
    auto everyone = [&](auto&& wanted) {
        view_.selected.clear();
        for (const Entity& e : w.entities())
            if (e.owner == me_ && isHuman(e.type) && !e.downed() && wanted(e)) view_.selected.push_back(e.id);
        st.knowsSelect |= !view_.selected.empty();
        st.keys = true;
    };
    switch (k.key) {
        case SDLK_SPACE: choose(); break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
            if (st.placing != Type::None || attackMove_ || view_.selected.empty()) choose();
            else {
                point();
                rightDown(w, scene, cam);
            }
            break;
        case SDLK_TAB: case SDLK_V: {  // round the people, or round the buildings
            std::vector<Id> all;
            for (const Entity& e : w.entities())
                if (e.owner == me_ && (k.key == SDLK_TAB ? isHuman(e.type) : isBuilding(e.type))) all.push_back(e.id);
            if (all.empty()) break;
            size_t i = shift ? all.size() - 1 : 0;
            if (view_.selected.size() == 1)
                if (const auto it = std::find(all.begin(), all.end(), view_.selected[0]); it != all.end())
                    i = (static_cast<size_t>(it - all.begin()) + (shift ? all.size() - 1 : 1)) % all.size();
            view_.selected = {all[i]};
            centreOn(cam, w, view_.selected);
            st.knowsSelect = st.keys = true;
            break;
        }
        case SDLK_Q: everyone([&](const Entity& e) { return e.type == Type::Gatherer && !w.child(e); }); break;
        case SDLK_W: everyone([](const Entity& e) { return e.type == Type::Hunter; }); break;
        case SDLK_E: everyone([](const Entity&) { return true; }); break;
        case SDLK_N: leapTo(w, cam, shift); st.keys = true; break;
        case SDLK_LEFTBRACKET: case SDLK_PAGEDOWN: cam.height = std::min(cam.height * 1.15f, 34.0f); break;
        case SDLK_RIGHTBRACKET: case SDLK_PAGEUP: cam.height = std::max(cam.height / 1.15f, 9.0f); break;
        default: break;
    }
}

void Hud::onEvent(const SDL_Event& e, const World& w, const Scene& scene, Camera& cam) {
    State& st = *state_;
    // Events speak in window points, everything else here in pixels.
    auto pixels = [&](float x, float y) {
        SDL_Window* win = SDL_GetWindowFromEvent(&e);
        return vec2(x, y) * (win ? SDL_GetWindowPixelDensity(win) : 1.0f);
    };
    switch (e.type) {
        case SDL_EVENT_QUIT: quit = true; break;
        case SDL_EVENT_WINDOW_MOUSE_ENTER: st.mouseInside = true; break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE: st.mouseInside = false; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            std::fill(std::begin(st.arrows), std::end(st.arrows), false);
            st.shift = st.panning = st.mapDrag = dragging_ = false;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            const bool down = e.type == SDL_EVENT_KEY_DOWN;
            const SDL_Keycode c = e.key.key;
            st.shift = (e.key.mod & SDL_KMOD_SHIFT) || (down && (c == SDLK_LSHIFT || c == SDLK_RSHIFT));
            const bool arrow = c == SDLK_LEFT || c == SDLK_RIGHT || c == SDLK_UP || c == SDLK_DOWN;
            if (arrow && down) st.keys = true;
            if (arrow && down && st.modal()) {
                const size_t n = st.choices.size();
                if (n) st.focus = (st.focus + (c == SDLK_LEFT || c == SDLK_UP ? n - 1 : 1)) % n;
            } else if (c == SDLK_LEFT) st.arrows[0] = down;
            else if (c == SDLK_RIGHT) st.arrows[1] = down;
            else if (c == SDLK_UP) st.arrows[2] = down;
            else if (c == SDLK_DOWN) st.arrows[3] = down;
            else if (down) key(e.key, w, scene, cam);
            break;
        }
        case SDL_EVENT_MOUSE_MOTION: {
            const vec2 at = pixels(e.motion.x, e.motion.y);
            if (st.panning) {
                const vec2 d = (mouse_ - at) / cam.pixelsPerUnit();
                cam.target += d.x * vec2(0.7071f, -0.7071f) + d.y * 2.0f * vec2(0.7071f);
            }
            if (st.keys && glm::length(vec2(e.motion.xrel, e.motion.yrel)) < 3) break;  // a nudged table is not a wish
            st.keys = false;
            mouse_ = at;
            st.mouseInside = true;
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            mouse_ = pixels(e.button.x, e.button.y);
            st.mouseInside = true;
            st.keys = false;
            layoutButtons(w);
            if (e.button.button == SDL_BUTTON_LEFT) leftDown(e.button, w, scene, cam);
            else if (e.button.button == SDL_BUTTON_MIDDLE) st.panning = !st.modal();
            else if (e.button.button == SDL_BUTTON_RIGHT && !st.modal()) rightDown(w, scene, cam);
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            mouse_ = pixels(e.button.x, e.button.y);
            if (e.button.button == SDL_BUTTON_MIDDLE) st.panning = false;
            if (e.button.button != SDL_BUTTON_LEFT) break;
            st.mapDrag = false;
            if (dragging_) {
                dragging_ = false;
                leftUp(w, scene, cam);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            if (st.modal()) break;
#ifdef __APPLE__
            // Two fingers on a trackpad slide the land, as in every Mac map; a wheel clicks in whole steps and zooms.
            // With command or option held the fingers zoom, and so does a pinch.
            const bool fingers = e.wheel.x != 0 || e.wheel.y != std::floor(e.wheel.y);
            if (fingers) st.trackpad = st.time;
            if ((fingers || st.time - st.trackpad < 1.5f) && !(SDL_GetModState() & (SDL_KMOD_GUI | SDL_KMOD_ALT))) {
                const vec2 d = vec2(e.wheel.x, -e.wheel.y) * cam.height * 0.045f;
                cam.target += d.x * vec2(0.7071f, -0.7071f) + d.y * 2.0f * vec2(0.7071f);
                break;
            }
#endif
            const vec2 before = groundAt(w, scene, cam, mouse_);
            cam.height = std::clamp(cam.height * std::pow(0.88f, e.wheel.y), 9.0f, 34.0f);
            cam.target += before - groundAt(w, scene, cam, mouse_);
            break;
        }
        case SDL_EVENT_PINCH_UPDATE:
            if (!st.modal() && e.pinch.scale > 0.01f) cam.height = std::clamp(cam.height / e.pinch.scale, 9.0f, 34.0f);
            break;
        default: break;
    }
}

void Hud::update(const World& w, const Scene& scene, Camera& cam, float dt) {
    State& st = *state_;
    st.time += dt;
    view_.orderAge += dt;
    for (Message& m : messages_) m.age += dt;
    std::erase_if(messages_, [](const Message& m) { return m.age > (m.grave ? 14.0f : 7.0f); });

    if (!st.modal()) {
        vec2 push(static_cast<float>(st.arrows[1]) - static_cast<float>(st.arrows[0]), static_cast<float>(st.arrows[3]) - static_cast<float>(st.arrows[2]));
        if (st.shift) push *= 2.2f;
        if (st.mouseInside && !st.keys && !st.panning && !dragging_) {
            const float margin = 6;
            if (mouse_.x < margin) push.x = -1;
            if (mouse_.x > cam.screen.x - margin) push.x = 1;
            if (mouse_.y < margin) push.y = -1;
            if (mouse_.y > cam.screen.y - margin) push.y = 1;
        }
        const vec2 d = push * cam.height * 1.1f * dt;
        cam.target += d.x * vec2(0.7071f, -0.7071f) + d.y * 2.0f * vec2(0.7071f);
    }
    if (st.mapDrag)
        for (const Region& r : st.regions)
            if (r.act == Act::Minimap) {
                const float half = r.size.x / 2;
                const vec2 q = (mouse_ - r.pos - vec2(half, half / 2)) / vec2(half, half / 2);
                cam.target = vec2(q.y + 1 + q.x, q.y + 1 - q.x) * (Map::N / 2.0f);
            }
    if (st.locked) {  // keep up with a beast that walks; let go once anything else moves the view
        const Entity* e = w.find(st.locked);
        if (!e || !shown(w, me_, *e) || !st.keys || cam.target != st.lockedAt || st.placing != Type::None || attackMove_) st.locked = {};
        else cam.target = st.lockedAt = flat(e->pos);
    } else cam.target = glm::clamp(cam.target, 2.0f, Map::N - 2.0f);

    std::erase_if(view_.selected, [&](Id id) {
        const Entity* e = w.find(id);
        return !e || !shown(w, me_, *e);
    });
    st.explainFor -= dt;
    if (st.keys == SDL_CursorVisible()) st.keys ? SDL_HideCursor() : SDL_ShowCursor();
    if (st.keys && !st.modal()) mouse_ = aim(w, scene, cam);
    view_.hovered = st.at(mouse_) || st.modal() || !(st.mouseInside || st.keys) ? Id{} : pick(w, scene, cam, mouse_);
    if (myPeople(w).empty()) {
        attackMove_ = false;
        st.buildMenu = false;
        st.placing = Type::None;
    }
    view_.ghost = {};
    if (st.placing != Type::None && !st.at(mouse_)) {
        const Tile corner = World::cornerFor(st.placing, exact(site(w, groundAt(w, scene, cam, mouse_))));
        view_.ghost = {st.placing, corner, w.canPlace(me_, st.placing, corner) && w.player(me_).canPay(def(st.placing).cost)};
    }
}

// --- the command grid -------------------------------------------------------------------------

void Hud::layoutButtons(const World& w) {
    State& st = *state_;
    buttons_.clear();
    const Player& pl = w.player(me_);
    auto add = [&](int slot, int glyph, std::string title, std::string body, SDL_Keycode hotkey) -> Button& {
        const float cell = 74 * st.s, gap = 6 * st.s;
        Button b;
        b.pos = vec2(st.screen.x - (368 + 340) * st.s, st.screen.y - 250 * st.s) +
                vec2(static_cast<float>(slot % 4), static_cast<float>(slot / 4)) * (cell + gap) + 8 * st.s;
        b.size = vec2(cell);
        b.glyph = glyph;
        b.title = std::move(title);
        b.body = std::move(body);
        b.hotkey = hotkey;
        b.key = hotkey == SDLK_ESCAPE ? "Esc" : std::string(1, static_cast<char>(std::toupper(static_cast<int>(hotkey))));
        b.command.player = static_cast<uint8_t>(me_);
        buttons_.push_back(std::move(b));
        return buttons_.back();
    };

    const std::vector<Id> people = myPeople(w);
    if (!people.empty()) {
        std::vector<Id> gatherers;
        bool grown = false;
        for (Id id : people)
            if (const Entity* e = w.find(id); e->type == Type::Gatherer) {
                gatherers.push_back(id);
                grown |= !w.child(*e);
            }
        if (st.buildMenu && !gatherers.empty()) {
            struct Plan { Type type; SDL_Keycode key; };
            constexpr Plan plans[] = {{Type::Hut, SDLK_H},       {Type::DryingRack, SDLK_D}, {Type::Stockpile, SDLK_S},
                                      {Type::Campfire, SDLK_C},  {Type::Lodge, SDLK_L},      {Type::Hearth, SDLK_E},
                                      {Type::HideFrame, SDLK_T}, {Type::Workshop, SDLK_K},   {Type::Smokehouse, SDLK_M},
                                      {Type::BoneHouse, SDLK_B}, {Type::SpiritPole, SDLK_P}};
            int slot = 0;
            for (const Plan& plan : plans) {
                const Def& d = def(plan.type);
                Button& b = add(slot++, glyphOf(w, Entity{.type = plan.type}), d.name, d.blurb, plan.key);
                b.cost = d.cost;
                b.place = plan.type;
                b.state = !grown ? Deny::People : d.needs != Tech::Count && !pl.has(d.needs) ? Deny::Know : pl.canPay(d.cost) ? Deny::None : Deny::Cost;
            }
            add(11, engine::GlCancel, "Back", "Put the plans away.", SDLK_ESCAPE);
            return;
        }
        int slot = 0;
        if (!gatherers.empty()) add(slot++, engine::GlHut, "Build", "Raise a shelter, a store or a fire.", SDLK_B);
        Button& a = add(slot++, engine::GlAttack, "Attack-move", "March and fight whatever threatens. At the other tribe's camp, hunters fill their arms from the stores and run home.", SDLK_A);
        a.command.kind = Command::AttackMove;
        Button& f = add(slot++, engine::GlFire, "Set fire", "Light the dry grass. The wind carries it, beasts run before it, and it spares nobody. Snow, water and worn earth stop it.", SDLK_F);
        f.command.kind = Command::Kindle;
        f.state = w.winter() ? Deny::Damp : Deny::None;
        Button& s = add(slot++, engine::GlStop, "Stop", "Drop what you are doing.", SDLK_S);
        s.command.kind = Command::Stop;
        s.command.units = people;
        Button& r = add(slot++, engine::GlRest, "Rest", "Lie down by a fire or in a hut until healed.", SDLK_R);
        r.command.kind = Command::Rest;
        r.command.units = people;
        return;
    }
    if (view_.selected.size() != 1) return;
    const Entity* e = w.find(view_.selected[0]);
    if (!e || e->owner != me_ || !isBuilding(e->type) || !e->built()) return;
    int slot = 0;
    auto train = [&](Type unit, int glyph, const char* title, const char* body, SDL_Keycode hotkey) {
        Button& b = add(slot++, glyph, title, body, hotkey);
        b.cost = def(unit).cost;
        b.state = w.canQueue(me_, *e, unit, Tech::Count);
        b.command.kind = Command::Train;
        b.command.units = {e->id};
        b.command.type = unit;
    };
    if (e->type == Type::Hearth)
        train(Type::Gatherer, engine::GlChild, "Raise a child", "A new life for the tribe. Children pick berries until they are grown.", SDLK_C);
    if (e->type == Type::Lodge)
        train(Type::Hunter, engine::GlHunter, "Teach a hunter", "A grown gatherer takes up the spear. Nobody new is born of it.", SDLK_T);
    constexpr SDL_Keycode techKey[] = {SDLK_X, SDLK_K, SDLK_O, SDLK_F, SDLK_L, SDLK_T, SDLK_G, SDLK_B, SDLK_S, SDLK_P, SDLK_H, SDLK_U, SDLK_I};
    for (int i = 0; i < static_cast<int>(Tech::Count); ++i) {
        const Tech t = static_cast<Tech>(i);
        if (def(t).at != e->type || pl.has(t)) continue;
        Button& b = add(slot++, glyphOf(t), def(t).name, def(t).blurb, techKey[i]);
        b.cost = def(t).cost;
        b.state = w.canQueue(me_, *e, Type::None, t);
        for (const Job& j : e->queue)
            if (j.unit == Type::None && j.tech == t) b.progress = static_cast<float>(j.ticks) / static_cast<float>(def(t).ticks);
        b.command.kind = Command::Research;
        b.command.units = {e->id};
        b.command.tech = t;
    }
}

// --- painting ---------------------------------------------------------------------------------

void Hud::draw(Ui& ui, const World& w, const Camera& cam) {
    State& st = *state_;
    st.s = ui.scale();
    st.screen = cam.screen;
    st.regions.clear();
    st.choices.clear();
    layoutButtons(w);

    if (dragging_ && glm::distance(mouse_, dragFrom_) >= 6) {
        const vec2 lo = glm::min(mouse_, dragFrom_), size = glm::abs(mouse_ - dragFrom_);
        ui.rect(lo, size, {kBone.r, kBone.g, kBone.b, 0.08f});
        ui.frame(lo, size, kBone, std::max(1.5f, 2 * st.s));
    }
    if (st.title) { drawOverlay(ui, w); return; }
    drawTopBar(ui, w);
    drawTribe(ui, w);
    drawSelection(ui, w);
    drawMinimap(ui, cam);
    drawCommands(ui, w);
    drawMessages(ui, w);
    if (st.keys && !st.modal()) {  // the ring that points
        const vec2 mid = cam.screen * 0.5f;
        const vec4 color = attackMove_ ? kRed : view_.hovered ? kOchre : kBone;
        const float r = 16 * st.s, line = std::max(2.0f, 4.0f * st.s), arm = 15 * st.s;
        for (const vec2 d : {vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1)}) {
            const vec2 a = mid + d * r, z = a + d * arm, lo = glm::min(a, z) - line * 0.5f, size = glm::abs(z - a) + line;
            ui.rect(lo - 1.0f, size + 2.0f, kShade);
            ui.rect(lo, size, color);
        }
        std::string what;
        if (const Entity* e = w.find(view_.hovered)) what = isHuman(e->type) && e->owner == me_ ? kNames[e->name] : def(e->type).name;
        if (!what.empty()) centred(ui, what, mid + vec2(0, 52 * st.s), 22 * st.s, color);
    }
    drawOverlay(ui, w);
}

void Hud::drawTopBar(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s, width = st.screen.x;
    const Player& pl = w.player(me_);
    ui.slab({0, 0}, {width, 64 * s});
    st.regions.push_back({{0, 0}, {width, 64 * s}});

    float x = 16 * s;
    auto stock = [&](int glyph, const std::string& value, const std::string& label, vec4 color) {
        ui.glyph(glyph, {x, 9 * s}, 40 * s, color);
        write(ui, value, {x + 44 * s, 32 * s}, 28 * s, color);
        write(ui, label, {x + 44 * s, 51 * s}, 17 * s, kDim);
        x += 114 * s;
    };
    const int meal = w.mealFor(me_), evenings = meal ? pl.food / meal : 0;
    stock(engine::GlFood, std::to_string(pl.food), evenings == 1 ? "1 evening" : std::to_string(evenings) + " evenings", pl.owed || evenings < 1 ? kRed : evenings < 2 ? kOchre : kBone);
    stock(engine::GlRaw, std::to_string(pl.raw), "raw meat", pl.raw ? kBone : kDim);
    stock(engine::GlWood, std::to_string(pl.wood), "wood", kBone);
    stock(engine::GlStone, std::to_string(pl.stone), "stone", kBone);
    stock(engine::GlPeople, std::to_string(pl.pop) + "/" + std::to_string(pl.popCap), "people", pl.pop >= pl.popCap ? kOchre : kBone);

    // What the hunt leaves, on a strip of its own.
    ui.slab({0, 64 * s}, {500 * s, 40 * s});
    st.regions.push_back({{0, 64 * s}, {500 * s, 40 * s}});
    x = 12 * s;
    auto part = [&](int glyph, int n, const char* label) {
        const vec4 color = n ? kBone : kDim;
        ui.glyph(glyph, {x, 68 * s}, 28 * s, color);
        const std::string count = std::to_string(n);
        write(ui, count, {x + 32 * s, 91 * s}, 25 * s, color);
        write(ui, label, {x + 38 * s + ui.textWidth(count, 25 * s), 91 * s}, 18 * s, kDim);
        x += 122 * s;
    };
    part(engine::GlHides, pl.parts.hide, "hides");
    part(engine::GlFur, pl.parts.fur, "furs");
    part(engine::GlBone, pl.parts.bone, "bones");
    part(engine::GlTusk, pl.parts.ivory, "ivory");

    // The sky: sun by day, moon by night, each crossing its arc.
    const float hour = static_cast<float>(w.dayTick()) / kDayTicks;
    const bool night = w.night();
    const float along = night ? std::fmod(hour - 0.78f + 1, 1.0f) / 0.42f : (hour - 0.20f) / 0.58f;
    const vec2 horizon(width / 2, 38 * s);
    for (int i = 0; i <= 12; ++i) {
        const float a = static_cast<float>(i) / 12 * 3.14159f;
        ui.rect(horizon + vec2(-std::cos(a) * 68, -std::sin(a) * 26) * s, vec2(3 * s), {kDim.r, kDim.g, kDim.b, 0.6f});
    }
    const float a = std::clamp(along, 0.0f, 1.0f) * 3.14159f;
    ui.glyph(night ? engine::GlMoon : engine::GlSun, horizon + vec2(-std::cos(a) * 68 - 13, -std::sin(a) * 26 - 13) * s, 28 * s,
             night ? kBlue : kOchre);
    centred(ui, "Day " + std::to_string(w.day()), {width / 2, 49 * s}, 22 * s, kBone, Font::Title);

    const int t = w.temperature();
    float rx = width / 2 + 90 * s;
    if (t < 0) {
        ui.glyph(engine::GlSnow, {rx, 13 * s}, 32 * s, kBlue);
        rx += 36 * s;
    }
    write(ui, std::to_string(t) + "°", {rx, 39 * s}, 30 * s, t < 0 ? kBlue : kBone);

    float right = width - 16 * s;
    auto badge = [&](int glyph, const std::string& text, vec4 color) {
        right -= ui.textWidth(text, 24 * s) + 44 * s;
        ui.glyph(glyph, {right, 11 * s}, 36 * s, color);
        write(ui, text, {right + 40 * s, 37 * s}, 24 * s, color);
        right -= 16 * s;
    };
    if (speed > 1) badge(engine::GlSpiral, "x" + std::to_string(speed), kBone);
    if (pl.grief > 0) badge(engine::GlGrief, "Mourning", kDim);
    if (pl.owed > 0) badge(engine::GlFood, pl.hungry > 1 ? "Starving" : "Hungry", kRed);
    if (paused && !st.modal()) centred(ui, "Paused", {width / 2, st.screen.y * 0.36f}, 54 * s, kBone, Font::Title);
}

void Hud::drawTribe(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s, cell = 30 * s, top = 106 * s;
    const int rows = std::max(1, static_cast<int>((st.screen.y - top - 270 * s) / cell));
    int i = 0;
    auto spot = [&] {
        const vec2 p(8 * s + static_cast<float>(i / rows) * cell, top + static_cast<float>(i % rows) * cell);
        ++i;
        return p;
    };
    for (const Entity& e : w.entities()) {
        if (e.owner != me_ || !isHuman(e.type)) continue;
        const vec2 p = spot();
        const bool picked = std::find(view_.selected.begin(), view_.selected.end(), e.id) != view_.selected.end();
        if (picked) ui.rect(p, vec2(cell), {kBone.r, kBone.g, kBone.b, 0.25f});
        const float size = w.child(e) ? cell * 0.75f : cell;
        ui.glyph(engine::GlHand, p + 1.5f + (cell - size) / 2, size, kShade);
        ui.glyph(engine::GlHand, p + (cell - size) / 2, size, stateTint(e, st.time));
        st.regions.push_back({p, vec2(cell), Act::Person, e.id.v});
        if (st.mouseInside && st.regions.back().has(mouse_)) write(ui, kNames[e.name], p + vec2(cell + 6 * s, cell * 0.75f), 22 * s, kBone);
    }
    for (uint16_t name : w.player(me_).fallen) {
        const vec2 p = spot();
        ui.glyph(engine::GlHandPrint2, p, cell, {0.55f, 0.55f, 0.55f, 0.9f});
        st.regions.push_back({p, vec2(cell)});
        if (st.mouseInside && st.regions.back().has(mouse_)) write(ui, std::string(kNames[name]) + ", gone", p + vec2(cell + 6 * s, cell * 0.75f), 22 * s, kDim);
    }
}

void Hud::drawSelection(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    if (view_.selected.empty()) return;
    const vec2 size(560 * s, 250 * s), at(0, st.screen.y - size.y);
    ui.slab(at, size);
    st.regions.push_back({at, size});

    if (view_.selected.size() > 1) {
        const int n = static_cast<int>(view_.selected.size()), cols = n > 18 ? 6 : n > 8 ? 5 : 4;
        const int rows = (n + cols - 1) / cols;
        const vec2 cell((size.x - 16 * s) / static_cast<float>(cols), std::min(76 * s, (size.y - 16 * s) / static_cast<float>(rows)));
        for (int i = 0; i < n; ++i) {
            const Entity* e = w.find(view_.selected[static_cast<size_t>(i)]);
            if (!e) continue;
            const vec2 p = at + 8 * s + vec2(static_cast<float>(i % cols), static_cast<float>(i / cols)) * cell;
            const float icon = std::min(cell.y - 10 * s, 44 * s), px = std::min(20 * s, cell.y * 0.45f);
            ui.rect(p, cell - 4 * s, {0.02f, 0.01f, 0, 0.35f});
            ui.glyph(glyphOf(w, *e), p + 2 * s, icon, isHuman(e->type) ? stateTint(*e, st.time) : kBone);
            write(ui, isHuman(e->type) ? kNames[e->name] : def(e->type).name, p + vec2(icon + 6 * s, icon * 0.6f), px, kBone);
            if (def(e->type).hp)
                bar(ui, p + vec2(icon + 6 * s, icon * 0.6f + 4 * s), {cell.x - icon - 16 * s, 13 * s},
                    static_cast<float>(e->hp) / static_cast<float>(def(e->type).hp), kRed);
            st.regions.push_back({p, cell - 4 * s, Act::Person, e->id.v});
        }
        return;
    }

    const Entity* e = w.find(view_.selected[0]);
    if (!e) return;
    const Def& d = def(e->type);
    const bool mine = e->owner == me_;
    ui.rect(at + 14 * s, vec2(120 * s), {0.02f, 0.01f, 0, 0.4f});
    ui.glyph(glyphOf(w, *e), at + 20 * s, 108 * s, mine && isHuman(e->type) ? stateTint(*e, st.time) : kBone);
    const float x = at.x + 150 * s, wide = size.x - 166 * s;
    float y = at.y + 46 * s;
    auto title = [&](const std::string& t) {
        write(ui, t, {x, y}, 38 * s, kBone, Font::Title);
        y += 30 * s;
    };
    auto line = [&](const std::string& t, vec4 color) { y = paragraph(ui, t, {x, y}, wide, 22 * s, color) + 2 * s; };
    auto meter = [&](const std::string& label, float part, vec4 color, const std::string& value) {
        write(ui, label, {x, y}, 20 * s, kDim);
        bar(ui, {x + 86 * s, y - 14 * s}, {wide - 170 * s, 16 * s}, part, color);
        write(ui, value, {x + wide - 76 * s, y}, 20 * s, kBone);
        y += 26 * s;
    };
    const std::string health = std::to_string(e->hp) + "/" + std::to_string(d.hp);
    const float hpPart = d.hp ? static_cast<float>(e->hp) / static_cast<float>(d.hp) : 0;

    if (isHuman(e->type)) {
        title(kNames[e->name]);
        std::string role = w.child(*e) ? "Child, grown in " + clock(static_cast<int>(e->grownAt - w.now())) : d.name;
        if (!mine) role = std::string(d.name) + " of the other tribe";
        line(role, kOchre);
        if (mine) {
            std::string now = doing(w, *e);
            if (e->downed()) now += " (" + clock(std::max(0, static_cast<int>(e->diesAt()) - static_cast<int>(w.now()))) + ")";
            line(now, e->downed() ? kRed : kBone);
        }
        y += 4 * s;
        meter("Health", hpPart, kRed, health);
        if (!mine) return;
        meter("Warmth", static_cast<float>(e->warmth) / kWarm, e->warmth < 350 ? kBlue : kOchre, e->warmth < 220 ? "freezing" : e->warmth < 500 ? "cold" : "warm");
        std::string rest;
        if (e->sick) rest = w.child(*e) ? "A fever. Needs the fire and a grown-up at their side." : "Ill. Rest by a fire, in a hut or a cave.";
        if (e->cargo) rest += (rest.empty() ? "Carries " : " Carries ") + std::to_string(e->cargo) +
                              (e->cargoRes == Res::Wood ? " wood" : e->cargoRes == Res::Stone ? " flint" : e->hasLoot() ? " stolen food" : e->cargoFrom == Type::BerryBush ? " berries" : " meat");
        if (e->parts.any()) {
            std::string what;
            auto item = [&](int n, const char* name) { if (n) what += (what.empty() ? "" : ", ") + std::to_string(n) + " " + name; };
            item(e->parts.hide, "hides");
            item(e->parts.fur, "furs");
            item(e->parts.bone, "bones");
            item(e->parts.ivory, "ivory");
            rest += (rest.empty() ? "With " : ", with ") + what;
        }
        if (!rest.empty()) line(rest, e->sick ? kMoss : kDim);
        return;
    }
    if (e->type == Type::Grave) {
        title("Here lies " + std::string(kNames[e->name]));
        line("The tribe remembers.", kDim);
        return;
    }
    title(d.name);
    if (e->type == Type::Boulder) {
        line("Right click it with grown people: they heave it over the edge.", kOchre);
        line("Many hands are quicker. It asks nobody whose side they are on.", kDim);
        return;
    }
    if (e->type == Type::Cave && !e->owner) {
        line(d.blurb, kDim);
        line("Send somebody in to make it yours, once nothing else lives there.", kOchre);
        return;
    }
    if (isBuilding(e->type)) {
        meter("Strength", hpPart, kRed, health);
        if (!mine) { line("Another tribe's", kDim); return; }
        if (!e->built()) {
            meter("Built", static_cast<float>(e->progress) / static_cast<float>(d.makeTicks), kOchre, std::to_string(e->progress * 100 / d.makeTicks) + "%");
            line("Right click it with gatherers to help.", kDim);
            return;
        }
        if (e->type == Type::Hearth || e->type == Type::Campfire) {
            meter("Fire", static_cast<float>(e->fuel) / static_cast<float>(fuelRoom(e->type)), kOchre, e->fuel ? std::to_string(e->fuel) + " wood" : "out!");
            if (!e->fuel) line("Gather wood, the fire is cold.", kRed);
        }
        if (e->amount && (e->type == Type::Hearth || e->type == Type::DryingRack)) line("Winter store " + std::to_string(e->amount) + ". You leave it alone, raiders will not.", kDim);
        if (d.pop) line("Shelters " + std::to_string(d.pop) + " people", kDim);
        if (e->queue.empty()) {
            if (!d.pop) line(d.blurb, kDim);
            return;
        }
        // What is in the making; the last one in line can be called off.
        if (e->queue[0].unit == Type::Gatherer && (!e->lit() || w.player(me_).owed)) line("No child is born to a cold fire or a hungry tribe.", kRed);
        float qx = x;
        for (size_t i = 0; i < e->queue.size(); ++i) {
            const Job& j = e->queue[i];
            const bool child = j.unit != Type::None;
            const int need = child ? def(j.unit).makeTicks : def(j.tech).ticks;
            const vec2 p(qx, y - 8 * s);
            ui.rect(p, vec2(56 * s), {0.02f, 0.01f, 0, 0.45f});
            ui.glyph(child ? engine::GlChild : glyphOf(j.tech), p + 6 * s, 44 * s, kBone);
            if (i == 0) bar(ui, p + vec2(0, 48 * s), {56 * s, 8 * s}, static_cast<float>(j.ticks) / static_cast<float>(need), kMoss);
            if (i == 0 && child && j.ticks >= need) write(ui, "needs a hut", p + vec2(0, 74 * s), 18 * s, kRed);
            if (i + 1 == e->queue.size()) {
                ui.glyph(engine::GlCancel, p + vec2(36 * s, -6 * s), 24 * s, kRed);
                st.regions.push_back({p, vec2(56 * s), Act::CancelJob, e->id.v});
            }
            qx += 62 * s;
        }
        return;
    }
    if (isAnimal(e->type)) {
        meter("Health", hpPart, kRed, health);
        line("Yields " + std::to_string(d.amount) + " meat.", kOchre);
        line(e->type == Type::Deer ? "Shy. Gatherers can hunt it." : e->type == Type::Mammoth ? "Peaceful until struck. Bring many spears."
                                                                                              : "A hunter of people. It fears fire.", kDim);
        return;
    }
    const char* what = e->type == Type::Tree ? "wood" : e->type == Type::Flint ? "stone" : e->type == Type::BerryBush ? "berries"
                       : e->type == Type::Shoal ? "fish" : "meat";
    line(std::to_string(e->amount) + " " + what + " left", kOchre);
    if (e->type == Type::Tree) line(e->burnt ? "Burnt. Some of the wood is still good." : e->felled() ? "Felled. The trunk is being cut up." : "Standing", kDim);
    if (e->type == Type::Carcass) line(std::string("What was a ") + lower(def(e->was).name) + ". It does not keep.", kDim);
    if (e->type == Type::Shoal) line("Fish wait for a patient spear.", kDim);
}

void Hud::drawCommands(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    const Player& pl = w.player(me_);
    if (!buttons_.empty()) {
        const vec2 at(st.screen.x - (368 + 340) * s, st.screen.y - 250 * s), size(332 * s, 250 * s);
        ui.slab(at, size);
        st.regions.push_back({at, size});
    }
    const Button* hover = nullptr;
    for (size_t i = 0; i < buttons_.size(); ++i) {
        const Button& b = buttons_[i];
        const bool over = st.mouseInside && mouse_.x >= b.pos.x && mouse_.y >= b.pos.y && mouse_.x < b.pos.x + b.size.x && mouse_.y < b.pos.y + b.size.y;
        if (over || (st.explainFor > 0 && st.explain == static_cast<int>(i))) hover = &b;
        const bool ready = b.state == Deny::None || b.progress >= 0;
        ui.rect(b.pos, b.size, over ? vec4(0.45f, 0.30f, 0.14f, 0.9f) : vec4(0.02f, 0.01f, 0, 0.5f));
        ui.frame(b.pos, b.size, {kDim.r, kDim.g, kDim.b, 0.5f}, std::max(1.0f, 1.5f * s));
        ui.glyph(b.glyph, b.pos + 10 * s, b.size.x - 20 * s, ready ? kBone : vec4(0.45f, 0.38f, 0.30f, 0.8f));
        write(ui, b.key, b.pos + vec2(4, 17) * s, 18 * s, ready ? kOchre : kDim);
        if (b.progress >= 0) bar(ui, b.pos + vec2(2, b.size.y - 12 * s), {b.size.x - 4, 10 * s}, b.progress, kMoss);
        st.regions.push_back({b.pos, b.size, Act::Button, static_cast<uint32_t>(i)});
    }
    if (!hover) return;
    const float width = 360 * s, px = 20 * s;
    const bool costs = hover->cost.food || hover->cost.wood || hover->cost.stone || hover->cost.parts.any();
    const Tech first = hover->place != Type::None ? def(hover->place).needs : hover->command.kind == Command::Research ? def(hover->command.tech).needs : Tech::Count;
    const std::string why = hover->state == Deny::Know && first != Tech::Count ? std::string("First learn: ") + def(first).name : hover->progress >= 0 ? "Already being worked out" : hover->state == Deny::Cost ? "" : reason(hover->state, pl, hover->cost);
    // Wrap once off screen to learn the height, then paint the panel and the text on it.
    int lines = 1;
    float used = 0;
    for (size_t i = 0; i < hover->body.size();) {
        size_t end = hover->body.find(' ', i);
        if (end == std::string::npos) end = hover->body.size();
        const float word = ui.textWidth(hover->body.substr(i, end - i + 1), px);
        if (used + word > width - 28 * s && used > 0) { ++lines; used = 0; }
        used += word;
        i = end + 1;
    }
    const float height = (60 + (costs ? 32 : 0) + (why.empty() ? 0 : 26)) * s + static_cast<float>(lines) * px * 1.1f;
    const vec2 at(std::min(st.screen.x - width - 8 * s, hover->pos.x), st.screen.y - 258 * s - height);
    ui.slab(at, {width, height});
    write(ui, hover->title, at + vec2(14, 34) * s, 28 * s, kBone, Font::Title);
    float y = paragraph(ui, hover->body, at + vec2(14, 60) * s, width - 28 * s, px, kDim);
    if (costs) {
        float x = at.x + 14 * s;
        auto price = [&](int glyph, int want, int have) {
            if (!want) return;
            const vec4 color = have < want ? kRed : kBone;
            ui.glyph(glyph, {x, y - 14 * s}, 28 * s, color);
            write(ui, std::to_string(want), {x + 32 * s, y + 8 * s}, 24 * s, color);
            x += 66 * s;
        };
        price(engine::GlFood, hover->cost.food, pl.food);
        price(engine::GlWood, hover->cost.wood, pl.wood);
        price(engine::GlStone, hover->cost.stone, pl.stone);
        price(engine::GlHides, hover->cost.parts.hide, pl.parts.hide);
        price(engine::GlFur, hover->cost.parts.fur, pl.parts.fur);
        price(engine::GlBone, hover->cost.parts.bone, pl.parts.bone);
        price(engine::GlTusk, hover->cost.parts.ivory, pl.parts.ivory);
        y += 34 * s;
    }
    if (!why.empty()) write(ui, why, {at.x + 14 * s, y}, px, kRed);
}

void Hud::drawMinimap(Ui& ui, const Camera& cam) {
    State& st = *state_;
    const float s = st.s, half = 165 * s;
    const vec2 size(368 * s, 250 * s), at = st.screen - size;
    ui.slab(at, size);
    st.regions.push_back({at, size});
    const vec2 c = at + size * 0.5f;
    ui.minimap(c, half);
    st.regions.push_back({c - vec2(half, half / 2), {half * 2, half}, Act::Minimap});

    // The camera never turns, so what it sees is an upright rectangle on the diamond.
    const float n = Map::N, k = std::sqrt(2.0f) * half / n;
    const vec2 mid = c + vec2((cam.target.x - cam.target.y) / n * half, ((cam.target.x + cam.target.y) / n - 1) * half / 2);
    const vec2 view = vec2(cam.height * cam.screen.x / cam.screen.y, cam.height) * k;
    const vec2 lo = glm::max(mid - view / 2.0f, at + 3 * s), hi = glm::min(mid + view / 2.0f, at + size - 3 * s);
    if (hi.x > lo.x && hi.y > lo.y) ui.frame(lo, hi - lo, kBone, std::max(1.0f, 2 * s));
}

void Hud::drawMessages(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    float y = 92 * s;
    for (size_t i = 0; i < messages_.size(); ++i) {
        const Message& m = messages_[i];
        const float px = (m.grave ? 36 : 24) * s, life = m.grave ? 14.0f : 7.0f;
        const float fade = std::clamp((life - m.age) / 1.5f, 0.0f, 1.0f);
        const Font f = m.grave ? Font::Title : Font::Body;
        const float width = ui.textWidth(m.text, px, f) + 32 * s;
        const vec2 at((st.screen.x - width) / 2, y - px);
        ui.rect(at, {width, px * 1.45f}, {0.07f, 0.05f, 0.03f, (m.grave ? 0.88f : 0.6f) * fade});
        write(ui, m.text, {at.x + 16 * s, y + px * 0.05f}, px, {m.color.r, m.color.g, m.color.b, fade}, f);
        if (m.hasPlace) st.regions.push_back({at, {width, px * 1.45f}, Act::Message, static_cast<uint32_t>(i)});
        y += px * 1.6f;
    }

    if (w.now() < 60 * kTicksPerSecond) {
        float hy = st.screen.y - 270 * s;
        auto hint = [&](bool known, const char* text) {
            if (known) return;
            centred(ui, text, {st.screen.x / 2, hy}, 26 * s, {kBone.r, kBone.g, kBone.b, 0.85f});
            hy -= 32 * s;
        };
        hint(st.knowsBuild, "With gatherers chosen, press B to build");
        hint(st.knowsOrder, st.keys ? "N points to food, wood and stone in turn. Return sends them there" : "Right click berry bushes, trees or fish to gather");
        hint(st.knowsSelect, st.keys ? "Q chooses all gatherers, Tab one after another" : "Click a person, or drag a box around several");
        if (!st.knowsOrder) hint(false, "Press / to see all the keys. You can play without a mouse");
    }
    if (attackMove_ && (st.mouseInside || st.keys)) write(ui, torch_ ? "Set fire where?" : "Attack where?", mouse_ + vec2(18, 8) * s, 22 * s, kRed);
}

void Hud::drawKeys(Ui& ui) {
    const State& st = *state_;
    const float s = st.s;
#ifdef __APPLE__
    const char *save = "Cmd S, Cmd O", *group = "Cmd 1-9, 1-9", *full = "Cmd F";
#else
    const char *save = "F5, F9", *group = "Ctrl 1-9, 1-9", *full = "F11";
#endif
    const std::pair<const char*, const char*> left[] = {
        {"Arrows", "carry the ring over the land"}, {"Shift + arrows", "faster"}, {"[  ]", "further away, closer"},
        {"Space", "choose what the ring is on"}, {"Space twice", "everyone of that kind in view"}, {"Shift + Space", "add to those chosen, or take out"},
        {"Return", "go, gather, hunt, help, attack"}, {"Tab", "next person"}, {"Q  W  E", "all gatherers, all hunters, everyone"},
        {".   ,", "next idle person, next idle hunter"}, {"V   H", "next building, the hearth"}};
    const std::pair<const char*, const char*> right[] = {
        {"N", "point to berries, wood, stone, fish, game"}, {"Shift + N", "the next one of that kind"},
        {"B", "build, then the letter on the plan"}, {"Return", "put it down where the ring is"}, {"A  F  S  R", "attack-move, set fire, stop, rest"},
        {"Shift + letter", "read what a command does and costs"}, {"Backspace", "go to the last alarm"}, {group, "make a group, choose it"},
        {"P   +  -", "pause, faster, slower"}, {save, "save, load"}, {full, "full screen"}};
    const vec2 size = vec2(1420, 640) * s, at = (st.screen - size) * 0.5f;
    ui.slab(at, size);
    centred(ui, "The keys", {st.screen.x / 2, at.y + 66 * s}, 48 * s, kBone, Font::Title);
    auto column = [&](const auto& rows, float x) {
        float y = at.y + 124 * s;
        for (const auto& [key, what] : rows) {
            write(ui, key, {x, y}, 25 * s, kOchre);
            write(ui, what, {x + 200 * s, y}, 24 * s, kBone);
            y += 41 * s;
        }
    };
    column(left, at.x + 44 * s);
    column(right, at.x + 730 * s);
    centred(ui, "Any key to go on", {st.screen.x / 2, at.y + size.y - 28 * s}, 23 * s, kDim);
}

void Hud::drawOverlay(Ui& ui, const World& w) {
    State& st = *state_;
    if (!st.modal()) return;
    const float s = st.s;
    const Player& pl = w.player(me_);
    auto chosen = [&](vec2 p, vec2 b, Act act) {   // under the mouse, or reached with the arrows
        st.choices.push_back({p, b, act});
        return st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, b}.has(mouse_);
    };
    auto choice = [&](const std::string& label, vec2 centre, float wide, Act act) {
        const vec2 b = vec2(wide, 56) * s, p = centre - b / 2.0f;
        const bool over = chosen(p, b, act);
        ui.rect(p, b, over ? vec4(0.45f, 0.30f, 0.14f, 0.95f) : vec4(0.02f, 0.01f, 0, 0.55f));
        ui.frame(p, b, kDim, std::max(1.0f, 2 * s));
        centred(ui, label, {centre.x, p.y + 38 * s}, 28 * s, kBone, Font::Title);
        st.regions.push_back({p, b, act});
    };
    if (st.title) {
        st.regions.push_back({{0, 0}, st.screen});
        const float x = st.screen.x / 2, y = st.screen.y;
        ui.rect({0, 0}, st.screen, {0.03f, 0.02f, 0.01f, 0.42f});
        ui.glyph(engine::GlMammoth, {x - 330 * s, y * 0.17f}, 130 * s, kOchre);
        ui.glyph(engine::GlHunter, {x + 200 * s, y * 0.17f}, 130 * s, kOchre);
        centred(ui, "Ensemble", {x, y * 0.30f}, 120 * s, kBone, Font::Title);
        centred(ui, "Six people, one fire, and winter on its way", {x, y * 0.30f + 56 * s}, 30 * s, kBone);
        float at = y * 0.55f;
        if (st.canContinue) { choice("Continue", {x, at}, 300, Act::Newest); at += 72 * s; }
        choice("New valley", {x, at}, 300, Act::NewValley);
        choice("Quit", {x, at + 72 * s}, 300, Act::Quit);
        return;
    }
    ui.rect({0, 0}, st.screen, {0.03f, 0.02f, 0.01f, 0.6f});
    st.regions.push_back({{0, 0}, st.screen});
    if (st.help) { drawKeys(ui); return; }
    const bool ended = st.ending != Ending::None && !st.endingDismissed;
    const vec2 size = vec2(ended ? 820 : 520, ended ? 700 : st.toolAge ? 340 : 470) * s, at = (st.screen - size) * 0.5f;
    const float mid = st.screen.x / 2;
    ui.slab(at, size);
    auto button = [&](const char* label, float cx, Act act) {
        const vec2 b = vec2(220, 60) * s, p(cx - b.x / 2, at.y + size.y - 90 * s);
        const bool over = chosen(p, b, act);
        ui.rect(p, b, over ? vec4(0.45f, 0.30f, 0.14f, 0.95f) : vec4(0.02f, 0.01f, 0, 0.55f));
        ui.frame(p, b, kDim, std::max(1.0f, 2 * s));
        centred(ui, label, {cx, p.y + 41 * s}, 30 * s, kBone, Font::Title);
        st.regions.push_back({p, b, act});
    };
    if (ended) {
        const bool won = st.ending == Ending::Victory;
        ui.glyph(won ? engine::GlDance : engine::GlSkull, {mid - 70 * s, at.y + 20 * s}, 140 * s, won ? kOchre : kDim);
        centred(ui, won ? "The valley is yours" : "The fire has gone cold", {mid, at.y + 215 * s}, 58 * s, won ? kOchre : kRed, Font::Title);
        centred(ui, std::to_string(w.day()) + (w.day() == 1 ? " day lived, " : " days lived, ") + std::to_string(pl.births) + (pl.births == 1 ? " child born" : " children born"),
                {mid, at.y + 262 * s}, 28 * s, kBone);
        float y = at.y + 318 * s;
        if (pl.fallen.empty()) centred(ui, "Nobody was lost.", {mid, y}, 28 * s, kMoss);
        else {
            centred(ui, "We remember", {mid, y}, 30 * s, kDim, Font::Title);
            const size_t cols = 5;
            for (size_t i = 0; i < pl.fallen.size() && i < 40; ++i) {
                const float cx = mid + (static_cast<float>(i % cols) - 2) * 150 * s;
                centred(ui, kNames[pl.fallen[i]], {cx, y + (40 + static_cast<float>(i / cols) * 30) * s}, 24 * s, kBone);
            }
        }
        if (won) {
            button("Stay a while", mid - 130 * s, Act::Continue);
            button("Quit", mid + 130 * s, Act::Quit);
        } else {
            button("New valley", mid - 130 * s, Act::NewValley);
            button("Quit", mid + 130 * s, Act::Quit);
        }
    } else if (st.toolAge) {
        ui.glyph(engine::GlToolAge, {mid - 55 * s, at.y + 18 * s}, 110 * s, kOchre);
        centred(ui, "The Tool Age", {mid, at.y + 178 * s}, 52 * s, kOchre, Font::Title);
        centred(ui, "What your people know will outlive them.", {mid, at.y + 222 * s}, 26 * s, kBone);
        button("Continue", mid, Act::Continue);
    } else {
        centred(ui, "Paused", {mid, at.y + 80 * s}, 52 * s, kBone, Font::Title);
        choice("Resume", {mid, at.y + 140 * s}, 440, Act::Resume);
        choice(kSaveLabel, {mid - 113 * s, at.y + 212 * s}, 214, Act::Save);
        choice(kLoadLabel, {mid + 113 * s, at.y + 212 * s}, 214, Act::Load);
        choice(sound ? "Sound is on  (M)" : "Sound is off  (M)", {mid, at.y + 284 * s}, 440, Act::Sound);
        choice("New valley", {mid - 113 * s, at.y + 356 * s}, 214, Act::NewValley);
        choice("Quit", {mid + 113 * s, at.y + 356 * s}, 214, Act::Quit);
        centred(ui, "Saved every morning and when you quit.  / shows the keys", {mid, at.y + 428 * s}, 21 * s, kDim);
    }
}

}  // namespace game
