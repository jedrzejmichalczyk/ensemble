// Everything the interface paints, and where it can be clicked.
#include <cmath>
#include <optional>
#include "game/hud_state.h"
#include "game/words.h"

namespace game {
namespace {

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

std::string doing(const World& w, const Entity& e) {
    if (e.airborne) return "Falling!";
    if (e.trapped) return "Down in a pit, climbing out";
    const Entity* t = w.find(e.target);
    const bool walking = e.work == Work::None;
    switch (e.task) {
        case Task::Idle: return !e.path.empty() ? "Picking up spears" : e.scared(w.now()) ? "Catching their breath" : e.type == Type::Hunter ? "Keeping watch" : "Waiting to be told";
        case Task::Move: return e.aggressive ? "Advancing, spear ready" : "Walking";
        case Task::Gather:
            if (e.lastWork == Type::Snare && e.spell > w.now()) return "Leaving the traps in peace for a while";
            switch (t ? t->type : e.lastWork) {
                case Type::Tree: return walking ? "Off to fell a tree" : t && t->felled() ? "Cutting up the fallen trunk" : "Felling a tree";
                case Type::BerryBush: return walking ? "Off to pick berries" : "Picking berries";
                case Type::Reeds: return walking ? "Off to the cattails" : "Digging up roots";
                case Type::Hazel: return walking ? "Off to the hazels" : "Gathering nuts";
                case Type::Snare: return walking ? "Going round the snares" : "Looking at a snare";
                case Type::TrapPit: return walking ? "Going round the pits" : "Covering a pit again";
                case Type::Flint: return walking ? "Off to the flint" : "Knapping flint";
                case Type::Shoal: return walking ? "Wading out to fish" : "Waiting for a fish";
                case Type::Carcass: return walking ? "Off to the kill" : "Cutting meat";
                case Type::Seal: return !e.path.empty() ? "Off to wait for a seal" : "Waiting for a seal, without stirring";
                default: return "Looking for work";
            }
        case Task::Return: if (e.hasLoot()) return "Running home with the loot"; return e.cargoRes == Res::Wood ? "Hauling wood home" : e.cargoRes == Res::Stone ? "Hauling flint home" : std::string("Carrying ") + wordFor(e.cargoFrom) + " home";
        case Task::Build:
            if (!t) return "Building";
            if (t->type == Type::Cave) return "Moving into the cave";
            if (t->undone) return (t->type == Type::Campfire ? walking ? "Off to put out the " : "Putting out the " : walking ? "Off to take down the " : "Taking down the ") + lower(def(t->type).name);
            if (!t->built() && (t->type == Type::Level || t->progress < 0)) return walking ? "Off to level the ground" : "Levelling the ground";
            return std::string(t->built() ? "Mending the " : isDug(t->type) ? "Digging the " : "Building the ") + lower(def(t->type).name);
        case Task::Attack: return t && isAnimal(t->type) ? "Hunting a " + lower(def(t->type).name) : t && isBuilding(t->type) ? (e.work == Work::Swing ? "Plundering their stores" : "Tearing down the " + lower(def(t->type).name)) : "Fighting";
        case Task::Flee: return e.scared(w.now()) ? "Has lost heart, running" : "Running for it";
        case Task::Bury: return t && t->rite == Rite::Carried ? "Carrying " + std::string(kNames[t->name]) + " to the grave" : t && t->rite == Rite::Open ? "Digging a grave for " + std::string(kNames[t->name]) : "Going to fetch the dead";
        case Task::Mourn: return "Standing by the grave";
        case Task::Beads: return walking ? "Off to string beads" : "Stringing beads";
        case Task::Meet: return e.path.empty() ? "At " + placeOf(w) + ", looking around" : "On the way to the meeting";
        case Task::Visit: return walking ? "Carrying a gift to the neighbours" : "Handing over the gift";
        case Task::Paint: return walking ? "Carrying ochre to the wall" : "Painting what has happened";
        case Task::Supper: return w.player(e.owner).teller == e.id ? "Telling a story" : w.player(e.owner).tale >= 0 ? "Listening" : e.path.empty() ? "Eating with the others" : "Coming to the evening meal";
        case Task::Warm: return e.within ? "Warming up inside" : "Warming up by the fire";
        case Task::Rest: return e.sick ? "Ill, resting" : e.hp * 10 < def(e.type).hp * 9 ? "Wounded, resting" : w.night() ? "Asleep" : e.within ? "Waiting inside" : "Resting";
        case Task::Tend: return (t && !t->downed() ? "Watching over " : t && t->bearer == e.id ? "Carrying to the fire: " : "Saving ") + (t ? std::string(kNames[t->name]) : "a friend");
        case Task::Learn: return "Learning the spear";
        case Task::Push: return walking ? "Off to the boulder" : "Heaving at the boulder";
        case Task::Kindle: return walking ? "Carrying an ember" : "Laying a fire in the grass";
        case Task::Hold: return e.work == Work::Brace ? "Spear planted, standing together" : walking && !e.path.empty() ? "Closing ranks" : "Standing together";
        case Task::Menace: return "";
        case Task::Down: return e.harm != Cause::Cold ? "Bleeding. Send someone to help" : e.bearer ? "Carried to the fire" : "Freezing to death. Carry them to a fire";
    }
    return "";
}

bool shownTo(const World& w, int me, const Entity& r) { return w.explored(me, tileOf(r.pos)); }

// How a living person is faring, as one colour.
vec4 stateTint(const Entity& e, float time) {
    if (e.downed()) return glm::mix(kRed, vec4(0.45f, 0.05f, 0.02f, 1), 0.5f + 0.5f * std::sin(time * 8));
    if (e.sick) return kMoss;
    if (e.warmth < 350) return kBlue;
    return e.hp * 5 < def(e.type).hp * 2 ? kRed : kOchre;
}

}  // namespace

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
    if (st.title || onStage) { drawOverlay(ui, w), drawTouches(ui); return; }
    for (const State::Gain& g : st.gains) {
        if (g.age < 0) continue;
        const vec2 p = cam.toScreen({g.at.x.toFloat(), std::max(w.map().height(g.at).toFloat(), 0.0f) + 1.5f + g.age * 0.6f, g.at.y.toFloat()});
        const vec4 color{kBone.r, kBone.g, kBone.b, std::clamp((1.8f - g.age) * 2, 0.0f, 1.0f)};
        ui.glyph(g.glyph, p + vec2(-30, -22) * st.s, 28 * st.s, color);
        write(ui, g.text, p, 24 * st.s, color);
    }
    for (const Entity& e : w.entities()) {                          // who is losing heart: ! gives ground, !! runs
        if (e.type == Type::None || !isHuman(e.type) || e.within || !(e.wavers(w.now()) || e.scared(w.now())) || (e.owner != me_ && !w.visible(me_, tileOf(e.pos)))) continue;
        const vec2 p = cam.toScreen({e.pos.x.toFloat(), std::max(w.map().height(e.pos).toFloat(), 0.0f) + 1.75f, e.pos.y.toFloat()});
        const bool runs = e.scared(w.now());
        for (const vec2 off : {vec2(1.5f), vec2(0)}) centred(ui, runs ? "!!" : "!", p + off * st.s, 40 * st.s, off.x > 0 ? kShade : runs ? kRed : kOchre, Font::Title);
    }
    for (const Entity& e : w.entities()) {                          // what is told stands in the smoke over the fire
        if (e.type != Type::Hearth || !e.owner || !w.visible(me_, tileOf(e.pos))) continue;
        const Player& teller = w.player(e.owner);
        if (teller.tale < 0 || static_cast<size_t>(teller.tale) >= teller.deeds.size()) continue;
        const float left = static_cast<float>(teller.taleEnds > w.now() ? teller.taleEnds - w.now() : 0) / kTicksPerSecond, gone = 9 - left;
        const float show = std::clamp(std::min(gone / 1.5f, left / 1.5f), 0.0f, 1.0f);
        const vec2 p = cam.toScreen({e.pos.x.toFloat(), std::max(w.map().height(e.pos).toFloat(), 0.0f) + 1.5f + 0.06f * gone, e.pos.y.toFloat()});
        const float big = (120 + 5 * gone) * st.s, sway = std::sin(st.time * 1.3f) * 9 * st.s;
        const int figure = glyphOf(teller.deeds[static_cast<size_t>(teller.tale)]);
        ui.glyph(figure, p + vec2(sway * 0.6f - big / 2 + 4 * st.s, -big + 5 * st.s), big, vec4(0.05f, 0.02f, 0.01f, show * 0.75f));
        for (int i = 3; i >= 0; --i)                                // the figure, and its trembling shadows
            ui.glyph(figure, p + vec2(sway * static_cast<float>(1 + i) * 0.6f - big / 2 + std::sin(st.time * 9 + static_cast<float>(i) * 2) * 2 * st.s, -big - static_cast<float>(i) * 7 * st.s), big,
                     vec4(1.0f, 0.62f - 0.1f * static_cast<float>(i), 0.26f - 0.05f * static_cast<float>(i), show * (i ? 0.16f : 0.85f)));
    }
    for (const Entity& e : w.entities()) {                          // a beast that weighs us up: ! and one that comes: !!
        const Entity* prey = isAnimal(e.type) && (e.task == Task::Menace || (e.task == Task::Attack && e.rushing > w.now())) ? w.find(e.target) : nullptr;
        if (!prey || prey->owner != me_ || !w.visible(me_, tileOf(e.pos)) || (e.type == Type::Lion && !e.aggressive)) continue;
        const vec2 p = cam.toScreen({e.pos.x.toFloat(), std::max(w.map().height(e.pos).toFloat(), 0.0f) + (e.type == Type::Wolf ? 1.0f : 1.7f), e.pos.y.toFloat()});
        const bool comes = e.task == Task::Attack;
        for (const vec2 off : {vec2(1.5f), vec2(0)}) centred(ui, comes ? "!!" : "!", p + off * st.s, 72 * st.s, off.x > 0 ? kShade : comes ? kRed : kOchre, Font::Title);
    }
    for (const Entity& e : w.entities()) {                          // who sleeps where
        if (e.owner != me_ || !isRoof(e.type)) continue;
        const int n = w.inside(e);
        if (!n) continue;
        const vec2 p = cam.toScreen({e.pos.x.toFloat(), std::max(w.map().height(e.pos).toFloat(), 0.0f) + 2.6f, e.pos.y.toFloat()});
        const int glyph = w.night() ? engine::GlRest : engine::GlPeople;
        ui.glyph(glyph, p + vec2(-40, -38) * st.s, 46 * st.s, kShade);
        ui.glyph(glyph, p + vec2(-42, -40) * st.s, 46 * st.s, kBlue);
        write(ui, std::to_string(n), p + vec2(11.5f, 1.5f) * st.s, 34 * st.s, kShade);
        write(ui, std::to_string(n), p + vec2(10, 0) * st.s, 34 * st.s, kBone);
    }
    drawWayRound(ui, w, cam);
    drawTopBar(ui, w);
    drawTribe(ui, w);
    drawSelection(ui, w);
    drawMinimap(ui, w, cam);
    if (st.wayMenu) drawWay(ui, w);                                 // what the buttons say comes on top of it
    drawCommands(ui, w);
    if (!st.wayMenu) drawMessages(ui, w);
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
    drawTouches(ui);
}

namespace {
void healthBar(Ui& ui, vec2 at, vec2 size, float part) { bar(ui, at, size, part, glm::mix(kRed, kMoss, std::clamp(part * 1.6f - 0.6f, 0.0f, 1.0f))); }
}  // namespace

Hud::Sitter Hud::sitter(const World& w, float scale) const {
    if (state_->title || onStage) return {};
    for (Id id : view_.selected) if (w.find(id)) return {id, glm::ivec2(kPicture * scale + 0.5f)};
    return {};
}

std::vector<Id> Hud::faces(const World& w) const {
    std::vector<Id> all;
    if (state_->title || onStage) return all;
    if (view_.selected.size() > 1) for (Id id : view_.selected) if (const Entity* e = w.find(id); e && isHuman(e->type)) all.push_back(id);
    if (const Meeting& m = w.meeting(); m.asking()) all.push_back(m.one), all.push_back(m.two);
    if (state_->talk == State::Talk::Over) for (const Outcome& o : outcomeOf(w, me_)) for (const Id id : o.who) if (const Entity* e = w.find(id); e && e->owner != me_) all.push_back(id);      // whoever has left us
    for (const Entity& e : w.entities()) if (e.owner == me_ && isHuman(e.type)) all.push_back(e.id);
    return all;
}

// A small face in a rim that says how they are faring. False if nobody has painted it yet.
bool Hud::drawFace(Ui& ui, const World&, const Entity& e, vec2 at, float size) {
    const int cell = faceOf ? faceOf(e.id) : -1;
    if (cell < 0) return false;
    const float rim = std::max(1.5f, size * 0.055f);
    const vec4 tint = stateTint(e, state_->time);
    ui.rect(at, vec2(size), kShade, size * 0.18f);
    ui.rect(at + rim * 0.4f, vec2(size - rim * 0.8f), tint, size * 0.17f);
    ui.likeness(at + rim, vec2(size - 2 * rim), cell, {}, e.downed() ? 0.65f : 1.0f);
    return true;
}

void Hud::drawPortrait(Ui& ui, const World& w, const Entity& e) {
    State& st = *state_;
    const float s = st.s;
    const vec2 size = vec2(kSitterWide, kSitterHigh) * s, at(0, st.screen.y - size.y), in = at + kPictureAt * s, pic(sitter(w, s).size);
    ui.slab(at, size);
    st.regions.push_back({at, size});
    ui.likeness(in, pic, -1, glm::ivec2(pic));
    st.regions.push_back({in, pic, Act::Person, e.id.v});
    ui.tusk(at + vec2(2, 6) * s, {52 * s, 232 * s}, false);
    ui.tusk(at + vec2(kSitterWide - 54, 6) * s, {52 * s, 232 * s}, true);
    const Def& d = def(e.type);
    if (!d.hp) return;
    const vec2 line = at + vec2(22, kPictureAt.y + kPicture.y + 9) * s;
    const float wide = (kSitterWide - 44) * s, part = static_cast<float>(e.hp) / static_cast<float>(d.hp);
    healthBar(ui, line, {wide, 20 * s}, part);
    centred(ui, std::to_string(e.hp) + " / " + std::to_string(d.hp), line + vec2(wide / 2, 16 * s), 19 * s, kBone);
    if (isHuman(e.type) && e.owner == me_) bar(ui, line + vec2(0, 22 * s), {wide, 9 * s}, static_cast<float>(e.warmth) / kWarm, e.warmth < 350 ? kBlue : kOchre);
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
        x += std::max(114 * s, 58 * s + ui.textWidth(label, 17 * s));
    };
    const int meal = w.mealFor(me_), evenings = meal ? pl.eats() / meal : 0;
    stock(engine::GlFire, std::to_string(pl.eats()), evenings == 1 ? "1 evening" : std::to_string(evenings) + " evenings", pl.owed || evenings < 1 ? kRed : evenings < 2 ? kOchre : kBone);
    stock(engine::GlRaw, std::to_string(pl.raw), "raw meat", pl.raw ? kBone : kDim);
    const int burns = w.burns(me_), nights = burns ? pl.wood / burns : 0;        // on the march there is no hearth to feed
    const int greasy = burns && pl.burnsFat() ? pl.parts.fat / std::max(w.fatPerDay(me_), 1) : 0;      // nights the lamps would see them through
    stock(engine::GlWood, std::to_string(pl.wood), !burns ? "wood" : nights == 1 ? "1 winter night" : std::to_string(nights) + " winter nights",
          !burns || nights + greasy >= w.winterDays() || (!w.winter() && w.season() != Season::Autumn) ? kBone : w.winter() && !nights && !greasy ? kRed : kOchre);
    stock(engine::GlStone, std::to_string(pl.stone), "flint", kBone);
    stock(engine::GlPeople, std::to_string(pl.pop) + (pl.marching ? "" : "/" + std::to_string(pl.popCap)), "people", !pl.marching && pl.pop >= pl.popCap ? kOchre : kBone);

    // The larder: what there is to eat, the perishable first. Below it what else the hunt leaves.
    const float larder = (pl.beads ? 860 : burns && pl.burnsFat() ? 800 : 742) * s;
    ui.slab({0, 64 * s}, {larder, 76 * s});
    st.shelf = larder;
    st.regions.push_back({{0, 64 * s}, {larder, 76 * s}});
    x = 12 * s;
    float row = 0;
    auto part = [&](int glyph, int n, const std::string& label) {
        const vec4 color = n ? kBone : kDim;
        ui.glyph(glyph, {x, 68 * s + row}, 28 * s, color);
        const std::string count = std::to_string(n);
        write(ui, count, {x + 32 * s, 91 * s + row}, 25 * s, color);
        write(ui, label, {x + 38 * s + ui.textWidth(count, 25 * s), 91 * s + row}, 18 * s, kDim);
        x += 122 * s;
    };
    part(engine::GlRaw, pl.food, "cooked");
    part(engine::GlFood, pl.berries, "berries");
    part(engine::GlRoot, pl.roots, "roots");
    part(engine::GlNut, pl.nuts, "nuts");
    part(engine::GlDried, pl.dried, "dried");
    part(engine::GlFat, pl.parts.fat, burns && pl.burnsFat() ? "fat, " + std::to_string(greasy) + (greasy == 1 ? " night" : " nights") : "fat");
    x = 12 * s;
    row = 35 * s;
    part(engine::GlHides, pl.parts.hide, "hides");
    part(engine::GlFur, pl.parts.fur, "furs");
    part(engine::GlBone, pl.parts.bone, "bones");
    part(engine::GlTusk, pl.parts.ivory, "ivory");
    if (pl.beads) part(engine::GlBeads, pl.beads, "beads");
    constexpr const char* seasons[] = {"Now: fish, cattails", "Now: berries, cattails", "Now: nuts, berries, fat deer", "Now: only the hunt"};
    write(ui, seasons[static_cast<int>(w.season())], {x + 6 * s, 91 * s + row}, 20 * s, w.winter() ? kBlue : kMoss);

    // On the march: how heavy, how tired, how long the embers live, how far.
    if (pl.marching) {
        int tired = 0;
        for (const Entity& e : w.entities()) if (e.type != Type::None && e.owner == me_ && isHuman(e.type)) tired = std::max(tired, e.tired);
        const vec2 at(width - 640 * s, 64 * s);
        ui.slab(at, {640 * s, 40 * s});
        st.regions.push_back({at, {640 * s, 40 * s}});
        float mx = at.x + 14 * s;
        auto word = [&](const std::string& value, const char* label, vec4 color) {
            write(ui, label, {mx, 91 * s}, 18 * s, kDim);
            mx += ui.textWidth(label, 18 * s) + 8 * s;
            write(ui, value, {mx, 91 * s}, 24 * s, color);
            mx += ui.textWidth(value, 24 * s) + 24 * s;
        };
        const int load = (w.laden(me_) * 100).floor();
        word(std::to_string(load) + "%", "load", load > 100 ? kRed : load > 75 ? kOchre : kBone);
        word(tired < 250 ? "fresh" : tired < 550 ? "tired" : tired < 850 ? "weary" : "spent", "legs", tired < 550 ? kBone : tired < 850 ? kOchre : kRed);
        word(pl.embers ? clock(pl.embers) : "cold", "embers", pl.embers > kEmberTicks / 4 ? kBone : kRed);
        if (pl.there) word(std::to_string(pl.there) + " of " + std::to_string(pl.pop), "arrived", kMoss);
        else if (w.map().kind == Land::Crossing) word(std::to_string(pl.farthest) + "%", "way", kBone);
    }

    // The sky: sun by day, moon by night, each crossing its arc.
    const float hour = static_cast<float>(w.dayTick()) / kDayTicks;
    const bool night = w.dark();
    const float dawn = static_cast<float>(w.sun().dawn) / 1000, dusk = static_cast<float>(w.sun().dusk) / 1000;
    const float along = dusk - dawn < 0.01f || dusk - dawn > 0.99f ? hour : night ? std::fmod(hour - dusk + 1, 1.0f) / (1 - dusk + dawn) : (hour - dawn) / (dusk - dawn);
    const vec2 horizon(width / 2, 38 * s);
    for (int i = 0; i <= 12; ++i) {
        const float a = static_cast<float>(i) / 12 * 3.14159f;
        ui.rect(horizon + vec2(-std::cos(a) * 68, -std::sin(a) * 26) * s, vec2(3 * s), {kDim.r, kDim.g, kDim.b, 0.6f});
    }
    const float a = std::clamp(along, 0.0f, 1.0f) * 3.14159f;
    ui.glyph(night ? engine::GlMoon : engine::GlSun, horizon + vec2(-std::cos(a) * 68 - 13, -std::sin(a) * 26 - 13) * s, 28 * s,
             night ? kBlue : kOchre);
    centred(ui, "Day " + std::to_string(w.day() - (w.map().kind == Land::Crossing ? 1 : 0)), {width / 2, 49 * s}, 22 * s, kBone, Font::Title);

    const int t = w.temperature(middleOf(w, me_));
    float rx = width / 2 + 90 * s;
    if (t < 0) {
        ui.glyph(engine::GlSnow, {rx, 13 * s}, 32 * s, kBlue);
        rx += 36 * s;
    }
    const bool far = w.north() > 0;
    write(ui, std::to_string(t) + "°", {rx, (far ? 34 : 39) * s}, 30 * s, t < 0 ? kBlue : kBone);
    if (far) write(ui, std::string(kNorth[w.north()].name) + ", " + std::to_string(kNorth[w.north()].latitude) + "\u00b0 N", {width / 2 + 90 * s, 54 * s}, 16 * s, kDim);
    const float after = drawSeason(ui, w, width / 2 + (far ? 236 : 202) * s);         // it stays where it is, whatever the weather


    // What else there is to know lies against the right edge; what finds no room there hangs below it.
    float right = width - 16 * s, low = 0;
    auto badge = [&](int glyph, const std::string& text, vec4 color, Act act = Act::Panel) {
        const float wide = ui.textWidth(text, 24 * s) + 44 * s;
        if (!low && right - wide < after + 12 * s) right = width - 16 * s, low = (pl.marching ? 104 : 64) * s;
        right -= wide;
        const Region r{{right - 8 * s, low + 6 * s}, {wide + 12 * s, 46 * s}, act};
        if (low) ui.rect({r.pos.x, low + 4 * s}, r.size, {0.07f, 0.05f, 0.03f, 0.76f});
        if (act != Act::Panel) {
            st.regions.push_back(r);
            if (st.mouseInside && r.has(mouse_)) color = kBone;
        }
        ui.glyph(glyph, {right, low + 11 * s}, 36 * s, color);
        write(ui, text, {right + 40 * s, low + 37 * s}, 24 * s, color);
        right -= 16 * s;
    };
    if (pace() != speed) badge(engine::GlMoon, "All asleep, x" + std::to_string(pace()), kBlue);
    else if (speed > 1) badge(engine::GlSpiral, "x" + std::to_string(speed), kBone);
    if (robbedLately(w)) badge(engine::GlAttack, "Thieves!", glm::mix(kRed, kBone, 0.5f + 0.5f * std::sin(st.time * 7)));
    // Who goes to the meeting, or is there: from the moment it is settled until they are on their way home nobody has to wonder whether that went through.
    if (const Party p = partyOf(w, me_); p.all()) {
        const auto some = [&](const std::vector<Id>& who) { return who.size() < 3 ? namesOf(w, who) : std::to_string(who.size()) + " of us"; };
        const bool one = p.all() == 1;
        badge(engine::GlDance, !w.meeting().on ? some(p.home) + (one ? " goes" : " go") + " to the meeting" + (w.soonMeeting() == w.day() ? " this morning" : " tomorrow") :
              !p.way.empty() ? some(p.way) + ": on the way to the meeting" : !p.there.empty() ? some(p.there) + ": at the meeting" : some(p.home) + ": not at the meeting yet", p.way.empty() && p.there.empty() && w.meeting().on ? kOchre : kMoss, Act::Party);
    } else if (const int next = w.soonMeeting(); next && !w.meeting().on && w.willing(3 - me_) && !w.unmarried(me_).empty())
        badge(engine::GlDance, std::string("Meeting ") + (next == w.day() ? "this morning" : "tomorrow") + (w.meeting().said[me_] == next ? ": nobody goes" : ": who goes?"), w.meeting().said[me_] == next ? kDim : kOchre, Act::Party);
    if (pl.grief > 0) badge(engine::GlGrief, "Mourning", kDim);
    if (pl.owed > 0) badge(engine::GlFood, pl.hungry > 1 ? "Starving" : "Hungry", kRed);
    if (paused && !st.modal()) centred(ui, "Paused", {width / 2, st.screen.y * 0.36f}, 54 * s, kBone, Font::Title);
}

// The year, six days of it: which season it is, how far it has gone, when the cold comes, and on which days the tribes meet. Returns where it ends.
float Hud::drawSeason(Ui& ui, const World& w, float x) {
    State& st = *state_;
    const float s = st.s;
    constexpr const char* names[] = {"Thaw", "Summer", "Autumn", "Winter"};
    constexpr int glyphs[] = {engine::GlRoot, engine::GlSun, engine::GlNut, engine::GlSnow};
    const vec4 inks[] = {kMoss, {0.93f, 0.78f, 0.36f, 1}, kOchre, kBlue};
    const int of = static_cast<int>(w.season()), today = w.day() % 6, left = w.winter() ? 6 - today : 4 - today;
    const std::string next = std::string(w.winter() ? "thaw " : "winter ") + (left == 1 ? "tomorrow" : "in " + std::to_string(left) + " days");
    ui.glyph(glyphs[of], {x, 10 * s}, 42 * s, inks[of]);
    const float text = x + 48 * s, bar = text + 124 * s, cell = 30 * s, gap = 4 * s, top = 25 * s, high = 14 * s;
    write(ui, names[of], {text, 33 * s}, 27 * s, inks[of], Font::Title);
    write(ui, next, {text, 53 * s}, 17 * s, left == 1 ? w.winter() ? kMoss : kOchre : kDim);
    constexpr int season[] = {0, 1, 1, 2, 3, 3};
    for (int i = 0; i < 6; ++i) {
        const vec2 p(bar + static_cast<float>(i) * (cell + gap), top);
        const vec4 ink = inks[season[i]];
        ui.rect(p, {cell, high}, {ink.r, ink.g, ink.b, i == today ? 1.0f : i < today ? 0.22f : 0.5f}, 3 * s);
        if (i == today) ui.frame(p - 3 * s, vec2(cell, high) + 6 * s, kBone, std::max(1.0f, 2 * s));
        if (i % 3 == 0 && w.find(w.meeting().mark)) ui.glyph(engine::GlHand, {p.x + cell / 2 - 8 * s, top + high + 5 * s}, 16 * s, i < today ? vec4(kDim.r, kDim.g, kDim.b, 0.5f) : kBone);       // the tribes meet
    }
    const float now = bar + static_cast<float>(today) * (cell + gap) + cell * static_cast<float>(w.dayTick()) / kDayTicks;
    ui.stroke({now, top - 9 * s}, {now, top + high + 3 * s}, 1.6f * s, 1.6f * s, kBone);
    const float end = bar + 6 * cell + 5 * gap;
    const Region all{{x, 4 * s}, {end - x, 56 * s}};
    st.regions.push_back(all);
    if (st.mouseInside && all.has(mouse_)) {
        constexpr const char* what[] = {"The thaw: fish run up the shallows and cattails sprout. Everything else is lean.", "Summer: berries and cattails, and everything dries fast. Lay in wood.",
                                        "Autumn: nuts for one day only, the last berries, and the deer are fat. Winter comes tomorrow.", "Winter: nothing grows, only the hunt feeds you, and the fires eat wood."};
        const std::string more = std::string(what[of]) + " A year has six days: thaw, two of summer, autumn, two of winter." + (w.find(w.meeting().mark) ? " A hand marks the days when the tribes meet." : "");
        const float wide = 520 * s, left_ = std::min(x, st.screen.x - wide - 12 * s);
        ui.slab({left_, 66 * s}, {wide, 128 * s});
        paragraph(ui, more, {left_ + 22 * s, 96 * s}, wide - 44 * s, 21 * s, kBone);
    }
    return end;
}

void Hud::drawTribe(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s, cell = 36 * s, top = 146 * s;
    const int rows = std::max(1, static_cast<int>((st.screen.y - top - 270 * s) / cell));
    int i = 0;
    auto spot = [&] {
        const vec2 p(8 * s + static_cast<float>(i / rows) * cell, top + static_cast<float>(i % rows) * cell);
        ++i;
        return p;
    };
    const Party party = partyOf(w, me_);
    for (const Entity& e : w.entities()) {
        if (e.owner != me_ || !isHuman(e.type)) continue;
        const vec2 p = spot();
        const bool picked = std::find(view_.selected.begin(), view_.selected.end(), e.id) != view_.selected.end();
        if (picked) ui.rect(p, vec2(cell), {kBone.r, kBone.g, kBone.b, 0.25f});
        const float size = w.child(e) ? cell * 0.75f : cell;
        if (!drawFace(ui, w, e, p + (cell - size) / 2 + 1.5f * s, size - 3 * s)) {
            ui.glyph(glyphOf(w, e), p + 1.5f + (cell - size) / 2, size, kShade);
            ui.glyph(glyphOf(w, e), p + (cell - size) / 2, size, stateTint(e, st.time));
        }
        for (const auto* some : {&party.home, &party.way, &party.there})        // a hand beside whoever goes to the meeting
            if (std::find(some->begin(), some->end(), e.id) != some->end()) ui.glyph(engine::GlHand, p + vec2(cell - 15 * s, -3 * s), 18 * s, kShade), ui.glyph(engine::GlHand, p + vec2(cell - 16 * s, -4 * s), 18 * s, some == &party.home ? kBone : kMoss);
        st.regions.push_back({p, vec2(cell), Act::Person, e.id.v});
        if (st.mouseInside && st.regions.back().has(mouse_)) write(ui, std::string(kNames[e.name]) + (w.child(e) ? ", child" : e.type == Type::Hunter ? ", hunter" : ", gatherer") + (kinOf(w.player(me_), e.life).empty() ? "" : ", " + kinOf(w.player(me_), e.life)), p + vec2(cell + 6 * s, cell * 0.75f), 22 * s, kBone);
    }
    for (const int life : w.player(me_).fallen) {
        const vec2 p = spot();
        ui.glyph(engine::GlHandPrint2, p, cell, {0.55f, 0.55f, 0.55f, 0.9f});
        st.regions.push_back({p, vec2(cell), Act::Life, static_cast<uint32_t>(life)});
        const std::string known = farewell(w.player(me_), life);
        if (st.mouseInside && st.regions.back().has(mouse_)) write(ui, kNames[w.player(me_).lives[static_cast<size_t>(life)].name] + (known.empty() ? std::string(", gone") : ", " + known + ", gone"), p + vec2(cell + 6 * s, cell * 0.75f), 22 * s, kDim);
    }
}

// A wall with a hole in it is no wall. Dots go from one side of the selected piece to the other, if there is a way.
void Hud::drawWayRound(Ui& ui, const World& w, const Camera& cam) {
    State& st = *state_;
    const Entity* e = view_.selected.size() == 1 ? w.find(view_.selected[0]) : nullptr;
    if (!e || !isBarrier(e->type) || e->owner != me_ || !e->built()) { st.round = {}; return; }
    if (st.round.wall != e->id || st.round.at + 10 < w.now()) st.round = {e->id, w.now(), w.wayRound(*e)};
    if (!st.round.way) return;
    const vec4 color = e->type == Type::Fence ? kBone : kRed;
    float n = 0;
    for (const Tile t : *st.round.way) {
        const float beat = 0.5f + 0.5f * std::sin(n++ * 0.7f - st.time * 5);
        if (!w.explored(me_, t)) continue;
        const Vec2 at = center(t);
        const vec2 p = cam.toScreen({at.x.toFloat(), std::max(w.map().height(at).toFloat(), 0.0f) + 0.15f, at.y.toFloat()});
        const float r = (4 + 3 * beat) * st.s;
        ui.rect(p - r - 1.5f * st.s, vec2(2 * r + 3 * st.s), {kShade.r, kShade.g, kShade.b, 0.6f}, r + 1.5f * st.s);
        ui.rect(p - r, vec2(2 * r), color, r);
    }
}

void Hud::drawSelection(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    if (view_.selected.empty()) return;
    const vec2 size(kWords * s, kBar * s), at((kSitterWide - 12) * s, st.screen.y - size.y);
    ui.slab(at, size);
    st.regions.push_back({at, size});
    for (Id id : view_.selected) if (const Entity* who = w.find(id)) { drawPortrait(ui, w, *who); break; }

    if (view_.selected.size() > 1) {
        const int n = static_cast<int>(view_.selected.size()), cols = n > 18 ? 6 : n > 9 ? 4 : 3;
        const int rows = (n + cols - 1) / cols;
        const vec2 cell((size.x - 32 * s) / static_cast<float>(cols), std::min(76 * s, (size.y - 16 * s) / static_cast<float>(rows)));
        for (int i = 0; i < n; ++i) {
            const Entity* e = w.find(view_.selected[static_cast<size_t>(i)]);
            if (!e) continue;
            const vec2 p = at + vec2(22, 8) * s + vec2(static_cast<float>(i % cols), static_cast<float>(i / cols)) * cell;
            const float icon = std::min({cell.y - 8 * s, cell.x * 0.52f, 62 * s}), px = std::min(20 * s, cell.y * 0.45f);
            ui.rect(p, cell - 4 * s, {0.02f, 0.01f, 0, 0.35f});
            if (!isHuman(e->type) || !drawFace(ui, w, *e, p + 2 * s, icon)) ui.glyph(glyphOf(w, *e), p + 2 * s, icon, isHuman(e->type) ? stateTint(*e, st.time) : kBone);
            const std::string name = isHuman(e->type) ? kNames[e->name] : def(e->type).name;
            write(ui, name, p + vec2(icon + 6 * s, icon * 0.6f), px * std::min(1.0f, (cell.x - icon - 12 * s) / ui.textWidth(name, px)), kBone);
            if (def(e->type).hp)
                healthBar(ui, p + vec2(icon + 6 * s, icon * 0.6f + 4 * s), {cell.x - icon - 16 * s, 11 * s}, static_cast<float>(e->hp) / static_cast<float>(def(e->type).hp));
            st.regions.push_back({p, cell - 4 * s, Act::Person, e->id.v});
        }
        return;
    }

    const Entity* e = w.find(view_.selected[0]);
    if (!e) return;
    const Def& d = def(e->type);
    const bool mine = e->owner == me_;
    const float x = at.x + 26 * s, wide = size.x - 44 * s;
    ui.glyph(glyphOf(w, *e), at + vec2(size.x - 62 * s, 14 * s), 46 * s, mine && isHuman(e->type) ? stateTint(*e, st.time) : kDim);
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

    if (isHuman(e->type)) {
        title(kNames[e->name]);
        std::string role = mine && !w.child(*e) && e->old ? w.fading(*e) ? "Very old and tired" : e->type == Type::Hunter ? "An old hunter" : "Old" : w.child(*e) ? "Child, grown in " + clock(static_cast<int>(e->grownAt - w.now())) : d.name;
        if (!mine) role = std::string(d.name) + " of the other tribe";
        else if (const std::string fame = fameOf(w, *e); !fame.empty() && !w.child(*e)) role += ", " + fame;
        if (mine) {                             // their deeds, as they are painted on the wall
            float from = at.x + size.x - 100 * s;
            for (const Deed& deed : w.player(me_).deeds)
                if (deed.who == e->name && deed.kind != Deed::Death && deed.kind != Deed::Buried && from > x + 190 * s) ui.glyph(glyphOf(deed), {from, at.y + 20 * s}, 32 * s, kOchre), from -= 36 * s;
        }
        line(role, kOchre);
        if (mine) {                             // whose they are: a click tells their whole life
            const std::string kin = upper(kinOf(w.player(me_), e->life));
            const float from = y - 20 * s;
            const bool over = st.mouseInside && Region{{x, from}, {wide, 24 * s}}.has(mouse_);
            if (!kin.empty()) line(kin + ".", over ? kBone : kDim);
            st.regions.push_back({{x, at.y + 14 * s}, {wide, y - at.y - 34 * s}, Act::Life, static_cast<uint32_t>(e->life)});
        }
        if (mine) {
            std::string now = doing(w, *e);
            if (e->downed()) now += " (" + clock(std::max(0, static_cast<int>(e->diesAt()) - static_cast<int>(w.now()))) + ")";
            line(now, e->downed() ? kRed : kBone);
            if (const Party p = partyOf(w, me_); std::find(p.home.begin(), p.home.end(), e->id) != p.home.end())
                line(w.meeting().on ? "Follows to the meeting as soon as they can." : w.soonMeeting() == w.day() ? "Sets out for the meeting this morning, by themselves." : "Sets out for the meeting tomorrow morning, by themselves.", kMoss);
        }
        y += 4 * s;
        if (!mine) return;
        meter("Warmth", static_cast<float>(e->warmth) / kWarm, e->warmth < 350 ? kBlue : kOchre, e->warmth < 220 ? "freezing" : e->warmth < 500 ? "cold" : "warm");
        if (w.player(me_).marching) meter("Legs", 1 - static_cast<float>(e->tired) / kSpent, e->tired > 700 ? kRed : kMoss, e->tired < 250 ? "fresh" : e->tired < 550 ? "tired" : e->tired < 850 ? "weary" : "spent");
        if (!w.child(*e) && (e->wary > w.now() || e->nerve < 95 || e->scared(w.now())))
            meter("Courage", static_cast<float>(e->nerve) / 100, e->nerve < kWavers ? kRed : kMoss, e->scared(w.now()) ? "broken" : e->nerve < kWavers ? "wavers" : "steady");
        std::string rest;
        if (!w.child(*e) && !e->sick) rest = e->darts ? std::to_string(e->darts) + (e->darts == 1 ? " spear to throw." : " spears to throw.") : "No spears left to throw.";
        if (e->missing > w.now() && !e->sick) {
            const std::vector<Moment>& story = w.player(me_).lives[static_cast<size_t>(e->life)].story;
            const auto last = std::find_if(story.rbegin(), story.rend(), [](const Moment& m) { return m.kind == Moment::Lost || m.kind == Moment::Farewell; });
            if (last != story.rend()) rest = std::string("Mourns ") + kNames[w.player(me_).lives[static_cast<size_t>(last->who)].name] + " and works half as fast.";
        }
        if (e->sick) rest = w.child(*e) ? "A fever. Needs the fire and a grown-up at their side." : "Ill. Rest by a fire, in a hut or a cave.";
        if (e->cargo) rest += (rest.empty() ? "Carries " : " Carries ") + std::to_string(e->cargo) +
                              (e->cargoRes == Res::Wood ? " wood" : e->cargoRes == Res::Stone ? " flint" : e->hasLoot() ? " stolen food" : std::string(" ") + wordFor(e->cargoFrom));
        if (e->parts.any()) {
            std::string what;
            auto item = [&](int n, const char* one, const char* more) { if (n) what += (what.empty() ? "" : ", ") + std::to_string(n) + " " + (n == 1 ? one : more); };
            item(e->parts.hide, "hide", "hides");
            item(e->parts.fur, "fur", "furs");
            item(e->parts.bone, "bone", "bones");
            item(e->parts.ivory, "ivory", "ivory");
            item(e->parts.fat, "fat", "fat");
            rest += (e->cargo ? ", with " : rest.empty() ? "Carries " : " Carries ") + what + ".";
        }
        if (!rest.empty()) line(rest, e->sick ? kMoss : kDim);
        if (const float low = at.y + size.y - 24 * s; y < low - 8 * s && !e->downed()) write(ui, wayOf(*e, w.child(*e)), {x, low}, 20 * s, {kOchre.r * 0.8f, kOchre.g * 0.8f, kOchre.b * 0.8f, 0.85f});
        return;
    }
    if (e->type == Type::Grave) {
        const std::string who(kNames[e->name]);
        if (e->unburied()) {
            title(who + " is dead");
            line(e->rite == Rite::Lying ? "By daylight somebody will carry them to a grave near the fire." : e->rite == Rite::Carried ? "On the way to the grave." : "The grave is being dug.", kDim);
            if (e->owner == me_) {
                line(e->goods ? std::string("Goes with them: ") + (e->goods == 3 ? "beads and a spear" : e->goods & kWithBeads ? "beads" : "a spear") : "What goes with them lightens the grief.", kOchre);
                if (e->rite == Rite::Lying) line("Nobody goes by themselves far from camp or where a beast prowls: select people and right click the body.", kDim);
            }
            return;
        }
        title(e->rite == Rite::Left ? "What is left of " + who : "Here lies " + who);
        line(e->rite == Rite::Left ? "Nobody came for them." : e->rite == Rite::Cairn ? "A few stones on the way." : e->goods ? "Laid in ochre, with gifts." : "Laid in ochre. The tribe remembers.", kDim);
        return;
    }
    title(d.name);
    if (isLandmark(e->type)) {
        line(d.blurb, kDim);
        const int next = w.nextMeeting(), days = next - w.day();
        if (w.meeting().on) line("The fire burns: both tribes are here today.", kOchre);
        else if (next) line(days == 0 ? "Today both tribes meet here." : days == 1 ? "Tomorrow both tribes meet here." : std::string("The next meeting is in ") + (days == 2 ? "two" : "three") + " days, " + (next % 6 ? "in autumn." : "in the thaw."), kOchre);
        else line("Nobody is left who would come here to meet us.", kDim);
        std::vector<Id> going = w.meeting().on ? w.meeting().guests : w.meeting().going;
        std::erase_if(going, [&](Id id) { const Entity* p = w.find(id); return !p || p->owner != me_; });
        if (!going.empty() && (w.meeting().on || days < 2)) line((w.meeting().on ? "Of ours: " : "They will go: ") + namesOf(w, going) + ".", kMoss);
        return;
    }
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
        if (!mine) {
            line("Another tribe's", kDim);
            if (e->type == Type::Hearth) line(mood(w, me_), w.player(3 - me_).regard < 0 ? kRed : kMoss);
            return;
        }
        if (e->undone) {
            const int done = 100 - std::max(e->progress, 0) * 100 / std::max(e->stood, 1);
            meter(e->type == Type::Campfire ? "Put out" : "Taken down", static_cast<float>(done) / 100, kOchre, std::to_string(done) + "%");
            const Cost good = w.salvage(*e);
            if (const std::string back = backAs(good.wood, good.stone, good.parts); !back.empty()) line("Comes back: " + back + ".", kMoss);
            line("Right click it with gatherers to help.", kDim);
            return;
        }
        if (!e->built()) {
            const int done = std::max(e->progress, 0) * 100 / d.makeTicks;
            meter(isDug(e->type) ? "Dug" : "Built", static_cast<float>(done) / 100, kOchre, std::to_string(done) + "%");
            if (e->progress < 0) line("First the ground is levelled.", kOchre);
            if (isDug(e->type) && w.frozen(tileOf(e->pos))) line("Frozen hard: digging takes four times as long. A fire close by would thaw it.", kBlue);
            line("Right click it with gatherers to help.", kDim);
            return;
        }
        if (e->type == Type::Hearth || e->type == Type::Campfire) {
            meter("Fire", static_cast<float>(e->fuel) / static_cast<float>(fuelRoom(e->type)), kOchre, e->fuel ? std::to_string(e->fuel) + (e->burnt ? " of fat, low" : " wood") : "out!");
            if (!e->fuel) line("Gather wood, the fire is cold.", kRed);
        }
        if (e->type == Type::Hearth && w.player(me_).owes) line("The neighbours gave us something. They wait for a gift in return.", kOchre);
        if (e->amount && (e->type == Type::Hearth || e->type == Type::DryingRack)) line("Winter store " + std::to_string(e->amount) + ". You leave it alone, raiders will not.", kDim);
        if (d.pop) {
            line(isRoof(e->type) ? "Beds for " + std::to_string(d.pop) + ". Right click it to send people in till morning." : "Room for " + std::to_string(d.pop) + " of the tribe. Whoever finds no bed sleeps round the fire.", kDim);
            std::string who;
            for (const Entity& p : w.entities()) if (p.type != Type::None && p.within == e->id) who += (who.empty() ? "" : ", ") + std::string(kNames[p.name]);
            if (!who.empty()) line("Inside: " + who, kBlue);
        }
        if (e->queue.empty()) {
            const Player& pl = w.player(me_);
            if (e->type == Type::Stockpile) {
                const Entity* near = nullptr;
                for (const Entity& r : w.entities())
                    if ((r.type == Type::Tree || r.type == Type::Flint) && shownTo(w, me_, r) && (!near || distance(r.pos, e->pos) < distance(near->pos, e->pos))) near = &r;
                if (near) {
                    const int far = distance(near->pos, e->pos).floor();
                    line(std::string(near->type == Type::Tree ? "Nearest tree: " : "Nearest flint: ") + std::to_string(far) + (far == 1 ? " step" : " steps") + (far > 9 ? ". Too far, build a new one by the trees." : ""), far > 9 ? kOchre : kMoss);
                }
            } else if (e->type == Type::DryingRack || e->type == Type::Smokehouse) {
                const bool rack = e->type == Type::DryingRack, off = rack && (w.winter() || w.dark());
                const int rate = (rack ? kDayTicks * 58 / 100 / kDryTicks : kDayTicks / kSmokeTicks);
                line(!pl.raw ? "Idle: there is no raw meat." : off ? (w.winter() ? "Idle: nothing dries in the frost." : "Waiting for daylight.") : !rack && !pl.wood ? "Idle: it needs wood." : (rack ? "Drying. " : "Smoking. ") + std::to_string(pl.raw) + " raw meat to go.", pl.raw && !off && (rack || pl.wood) ? kMoss : kOchre);
                line("Up to " + std::to_string(rate) + " a day. Dried meat in store: " + std::to_string(pl.dried) + ".", kBone);
            } else if (e->type == Type::StoragePit) {
                int pits = 0;
                for (const Entity& p : w.entities()) pits += p.type == Type::StoragePit && p.owner == me_ && p.built();
                line("Raw meat lying cold: " + std::to_string(w.cold(me_)) + " of " + std::to_string(pits * kPitMeat) + (pits > 1 ? " in " + std::to_string(pits) + " pits." : "."), kBone);
            } else if (e->type == Type::RoastPit) {
                const int t = w.dayTick();
                if (e->amount) line("Meat under the earth: " + std::to_string(roasted(e->amount)) + " food in " + clock(kUnearth - t), kMoss);
                else if (e->fuel) line("The stones are getting hot. The meat goes in at noon.", kOchre);
                else line(t > kMorning && t < kStoke ? "The fire is lit later in the morning." : "Until tomorrow the stones are cold.", kDim);
                if (!pl.raw && !e->amount) line("There is no raw meat to roast.", kOchre);
                else if (pl.wood < kRoastWood && !e->amount && !e->fuel) line("It needs " + std::to_string(kRoastWood) + " wood every morning.", kOchre);
            } else if (e->type == Type::TrapPit) {
                line(e->amount ? "It lies open and catches nothing until somebody covers it." : "Covered. Something may run into it.", e->amount ? kOchre : kMoss);
                bool tended = false;
                for (const Entity& p : w.entities()) tended |= p.owner == me_ && isHuman(p.type) && p.lastWork == Type::Snare;
                if (!tended) line("Nobody goes round snares and pits. Send somebody.", kOchre);
            } else if (isBarrier(e->type) && st.round.way) {
                const bool fence = e->type == Type::Fence, open = !st.round.way->empty();
                line(open ? std::string(fence ? "Herds" : "Strangers") + " can walk round it, the way the dots go." : fence ? "Closed: no herd gets past it." : "Closed: strangers have to break through.", !open ? kMoss : fence ? kBone : kOchre);
            } else if (e->type == Type::Snare) {
                line(e->amount ? "A hare hangs in it." : "Empty.", e->amount ? kMoss : kDim);
                if (!w.haresCome(e->pos)) line("Useless here: the camp has grown too close.", kRed);
                bool tended = false;
                for (const Entity& p : w.entities()) tended |= p.owner == me_ && isHuman(p.type) && p.lastWork == Type::Snare;
                if (!tended) line("Nobody goes round the snares. Send somebody.", kOchre);
            }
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
        line("Yields " + std::to_string(d.amount) + " meat" + (e->type == Type::Seal ? " and " + std::to_string(d.parts.fat) + " fat." : "."), kOchre);
        line(e->type == Type::Deer ? "Shy. Gatherers can hunt it." : e->type == Type::Mammoth ? "Peaceful until struck. Bring many spears." : e->type == Type::Seal ? "It dives when it sees anybody move. Send a hunter to wait where it comes up."
                                                                                              : "A hunter of people. It fears fire.", kDim);
        return;
    }
    const char* what = e->type == Type::Tree ? "wood" : e->type == Type::Flint ? "flint" : e->type == Type::Carcass ? "meat" : wordFor(e->type);
    line(std::to_string(e->amount) + " " + what + " left", kOchre);
    if (e->type == Type::Tree) line(e->drifted() ? "Driftwood. The sea has brought it from where trees grow." : e->burnt ? "Burnt. Some of the wood is still good." : e->felled() ? "Felled. The trunk is being cut up." : "Standing", kDim);
    if (e->type == Type::Carcass) line(std::string("What was a ") + lower(def(e->was).name) + ". It does not keep.", kDim);
    if (e->type == Type::Shoal) line(w.season() == Season::Spring ? "They run up from the sea. Every catch is a big one." : w.winter() ? "Under the ice. Half of the strikes miss." : "Fish wait for a patient spear.", w.season() == Season::Spring ? kMoss : kDim);
    if (e->type == Type::BerryBush) line(w.ripe(e->type) ? "Ripe until winter. They will not fill again this year." : "Bare until summer.", w.ripe(e->type) ? kMoss : kDim);
    if (e->type == Type::Hazel) line(w.ripe(e->type) ? "Ripe, today only. Nuts keep all year." : "Ripe for one day, in autumn.", w.ripe(e->type) ? kMoss : kDim);
    if (e->type == Type::Reeds) line(w.ripe(e->type) ? "Their roots can be dug from the thaw to the frost, and keep." : "Frozen into the bank until the thaw.", w.ripe(e->type) ? kMoss : kDim);
}

void Hud::drawCommands(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    const Player& pl = w.player(me_);
    if (!buttons_.empty()) {
        const vec2 at(st.screen.x - (kMap + kCard - 8) * s, st.screen.y - kBar * s), size(kCard * s, kBar * s);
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
    const Tech first = hover->place != Type::None ? w.needs(hover->place) : hover->command.kind == Command::Research ? def(hover->command.tech).needs : Tech::Count;
    const std::string why = hover->state == Deny::Know && first != Tech::Count ? std::string("First learn: ") + def(first).name : hover->progress >= 0 ? "Already being worked out" : hover->state == Deny::Cost ? "" : reason(hover->state, pl, hover->cost);
    // Wrap once off screen to learn the height, then paint the panel and the text on it.
    const auto linesOf = [&](const std::string& text) {
        int lines = 1;
        float used = 0;
        for (size_t i = 0; i < text.size();) {
            size_t end = text.find(' ', i);
            if (end == std::string::npos) end = text.size();
            const float word = ui.textWidth(text.substr(i, end - i + 1), px);
            if (used + word > width - 28 * s && used > 0) { ++lines; used = 0; }
            used += word;
            i = end + 1;
        }
        return static_cast<float>(lines) * px * 1.1f;
    };
    const float height = (60 + (costs ? 32 : 0) + (why.empty() ? 0 : 4)) * s + linesOf(hover->body) + (why.empty() ? 0 : linesOf(why));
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
        price(engine::GlFood, hover->cost.food, pl.eats());
        price(engine::GlWood, hover->cost.wood, pl.wood);
        price(engine::GlStone, hover->cost.stone, pl.stone);
        price(engine::GlHides, hover->cost.parts.hide, pl.parts.hide);
        price(engine::GlFur, hover->cost.parts.fur, pl.parts.fur);
        price(engine::GlBone, hover->cost.parts.bone, pl.parts.bone);
        price(engine::GlTusk, hover->cost.parts.ivory, pl.parts.ivory);
        if (isLine(hover->place)) write(ui, "for every step", {x, y + 8 * s}, px, kDim);
        y += 34 * s;
    }
    if (!why.empty()) paragraph(ui, why, {at.x + 14 * s, y}, width - 28 * s, px, kRed);
}

// Whatever is pressed lights up and rings out; what cannot be done just now turns red and shakes its head.
void Hud::drawTouches(Ui& ui) {
    for (const State::Touch& t : state_->touches) {
        const float s = state_->s, u = std::clamp(t.age / (t.refused ? 0.40f : 0.32f), 0.0f, 1.0f), left = 1 - u;
        const vec4 c = t.refused ? kRed : vec4(1.0f, 0.86f, 0.58f, 1);
        const vec2 at = t.pos + vec2(t.refused ? std::sin(t.age * 46) * 5 * s * left : 0, 0), out(t.refused ? 0 : 9 * s * (1 - left * left));
        ui.rect(at, t.size, {c.r, c.g, c.b, 0.50f * left * left});
        ui.frame(at - out, t.size + 2.0f * out, {c.r, c.g, c.b, left}, std::max(2.0f, 3 * s));
    }
}

void Hud::drawMinimap(Ui& ui, const World& w, const Camera& cam) {
    State& st = *state_;
    const float s = st.s, half = 165 * s;
    const vec2 size(kMap * s, kBar * s), at = st.screen - size;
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

    // Thieves: the store they were at, and every one of them in sight who carries something of ours.
    auto spot = [&](vec2 p) { return c + vec2((p.x - p.y) / n * half, ((p.x + p.y) / n - 1) * half / 2); };
    const float pulse = 0.5f + 0.5f * std::sin(st.time * 7);
    if (const Entity* mark = w.find(w.meeting().mark)) {        // where the tribes meet; on the day before and on the day itself it calls
        const float r = (w.soonMeeting() ? 13 + 3 * pulse : 11) * s;
        const vec2 p = spot(flat(mark->pos));
        ui.glyph(engine::GlHand, p - r - 1.5f * s, vec2(2 * r + 3 * s).x, {0.05f, 0.03f, 0.02f, 0.9f});
        ui.glyph(engine::GlHand, p - r, 2 * r, w.soonMeeting() ? glm::mix(kOchre, kBone, pulse) : kBone);
    }
    if (robbedLately(w)) {
        const float r = (9 + 9 * pulse) * s;
        ui.frame(spot(st.robbedAt) - r, vec2(2 * r), kRed, std::max(2.0f, 3 * s));
    }
    for (const Entity& e : w.entities())
        if (e.type == Type::Hunter && e.owner != me_ && e.hasLoot() && w.visible(me_, tileOf(e.pos))) ui.rect(spot(flat(e.pos)) - 5 * s, vec2(10 * s), glm::mix(kRed, kBone, pulse));
}

bool Hud::robbedLately(const World& w) const { return state_->robbed && w.now() - state_->robbed < 25 * kTicksPerSecond; }

// The lands one after the other, north at the top: what is known of each before one goes there.
void Hud::drawWay(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s, high = 98 * s;
    const vec2 size(1010 * s, 158 * s + high * static_cast<float>(kFarthest + 1)), at((st.screen.x - size.x) / 2, st.screen.y - (kBar + 24) * s - size.y);
    ui.slab(at, size);
    st.regions.push_back({at, size});
    ui.glyph(engine::GlNorth, at + vec2(26, 18) * s, 54 * s, kOchre);
    write(ui, "The way north", at + vec2(94, 58) * s, 38 * s, kOchre, Font::Title);
    const float sun = at.x + 640 * s, cold = at.x + 775 * s, wood = at.x + 880 * s;
    write(ui, "midwinter sun", {sun, at.y + 58 * s}, 18 * s, kDim), write(ui, "colder by", {cold, at.y + 58 * s}, 18 * s, kDim), write(ui, "trees", {wood, at.y + 58 * s}, 18 * s, kDim);
    const float line = at.x + 52 * s, top = at.y + 90 * s;
    ui.rect({line - 1.5f * s, top + high * 0.4f}, {3 * s, high * static_cast<float>(kFarthest)}, {kDim.r, kDim.g, kDim.b, 0.5f});
    for (int i = 0; i <= kFarthest; ++i) {
        const Country& c = kNorth[i];
        const float y = top + high * static_cast<float>(kFarthest - i);
        const bool here = i == w.north(), next = i == w.north() + 1;
        const vec4 ink = next ? kOchre : here ? kBone : kDim;
        if (next) ui.rect({at.x + 84 * s, y - 4 * s}, {size.x - 104 * s, high - 6 * s}, {0.45f, 0.30f, 0.14f, 0.30f});
        if (here) ui.glyph(engine::GlPeople, {line - 24 * s, y + 14 * s}, 48 * s, kBone);
        else ui.rect(vec2(line - 6 * s, y + 32 * s), vec2(12 * s), i < w.north() ? kDim : ink);
        const std::string name = c.name;
        write(ui, name, {at.x + 94 * s, y + 32 * s}, 30 * s, ink, Font::Title);
        write(ui, std::to_string(c.latitude) + "\u00b0 N" + (here ? ", we are here" : ""), {at.x + 106 * s + ui.textWidth(name, 30 * s, Font::Title), y + 32 * s}, 21 * s, kDim);
        paragraph(ui, c.blurb, {at.x + 94 * s, y + 58 * s}, 520 * s, 20 * s, next || here ? kBone : kDim);
        const int hours = ((c.winter.dusk - c.winter.dawn) * 24 + 500) / 1000;
        write(ui, hours ? std::to_string(hours) + " hours" : "none", {sun, y + 38 * s}, 25 * s, hours ? ink : kBlue);
        write(ui, c.colder ? std::to_string(c.colder) + "\u00b0" : "-", {cold, y + 38 * s}, 25 * s, c.colder > 10 ? kBlue : ink);
        bar(ui, {wood, y + 22 * s}, {96 * s, 14 * s}, static_cast<float>(c.trees) / 100, kMoss);
    }
    // What decides most: whether there is time for roofs over there, and who will hunt in a year.
    const int all = w.player(me_).pop, old = static_cast<int>(std::count_if(w.entities().begin(), w.entities().end(), [&](const Entity& e) { return e.type != Type::None && e.owner == me_ && isHuman(e.type) && e.old; }));
    const int left = 3 - w.day() % 6;                               // days until the winter, once we are there
    const std::string time = left > 1 ? "If we go now, we have " + std::string(left == 3 ? "three days" : "two days") + " for roofs and wood before the winter." : "If we go now, winter comes the day after we arrive. Better go in spring.";
    const std::string age = old * 3 <= all ? "" : " " + std::to_string(old) + " of our " + std::to_string(all) + " are old: who will hunt next year?";
    paragraph(ui, whatFits(w, me_), {at.x + 94 * s, at.y + size.y - 80 * s}, 680 * s, 20 * s, kBone);
    write(ui, time + age, {at.x + 94 * s, at.y + size.y - 24 * s}, 22 * s, left > 1 && age.empty() ? kMoss : kOchre);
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
        if (y - px < 140 * s && st.shelf + width > st.screen.x) y = 146 * s + px;                 // too long to stand beside the stores: below them
        const vec2 at(y - px < 140 * s ? std::max((st.screen.x - width) / 2, st.shelf + 8 * s) : (st.screen.x - width) / 2, y - px);
        ui.rect(at, {width, px * 1.45f}, {0.07f, 0.05f, 0.03f, (m.grave ? 0.88f : 0.76f) * fade});
        const vec3 ink = m.color == kRed ? vec3(1.0f, 0.46f, 0.33f) : m.color == kMoss ? vec3(0.70f, 0.84f, 0.42f) : vec3(m.color);        // letters this thin need more light
        write(ui, m.text, {at.x + 16 * s, y + px * 0.05f}, px, vec4(ink, fade), f);
        if (m.hasPlace) st.regions.push_back({at, {width, px * 1.45f}, Act::Message, static_cast<uint32_t>(i)});
        y += px * 1.6f;
    }

    if (w.now() < 60 * kTicksPerSecond) {
        std::vector<const char*> hints;                             // the first words anybody reads here
        if (!st.knowsOrder) hints.push_back("Press / to see all the keys. You can play without a mouse");
        if (!st.knowsSelect) hints.push_back(st.keys ? "Q chooses all gatherers, Tab one after another" : "Click a person, or drag a box around several");
        if (!st.knowsOrder) hints.push_back(st.keys ? "N points to food, wood and flint in turn. Return sends them there" : "Right click berries, cattails, trees or fish to gather");
        if (!st.knowsBuild) hints.push_back("With gatherers chosen, press B to build");
        const float px = 26 * s, high = 32 * s, low = st.screen.y - 270 * s, top = low - high * static_cast<float>(hints.size()) + 2 * s;
        float wide = 0;
        for (const char* h : hints) wide = std::max(wide, ui.textWidth(h, px, Font::Body));
        if (!hints.empty()) ui.rect({(st.screen.x - wide) / 2 - 20 * s, top - 6 * s}, {wide + 40 * s, low - top + 18 * s}, {0.07f, 0.05f, 0.03f, 0.6f});
        for (size_t i = 0; i < hints.size(); ++i) centred(ui, hints[i], {st.screen.x / 2, low - high * static_cast<float>(hints.size() - 1 - i)}, px, kBone);
    }
    if (const Ghost& g = view_.ghost; g.type != Type::None) {       // what is drawn: how much of it, and what it takes
        const int n = static_cast<int>(std::count(g.fits.begin(), g.fits.end(), true));
        const Tile spot = g.tiles.empty() ? g.corner : g.tiles.back();
        std::string what;
        if (g.type == Type::Level && !g.tiles.empty()) what = std::to_string(std::abs(g.tiles.back().x - g.tiles[0].x) + 1) + " by " + std::to_string(std::abs(g.tiles.back().y - g.tiles[0].y) + 1) + " steps" + (n ? "" : ", nothing to do");
        else if (isLine(g.type)) {
            what = std::to_string(n) + (n == 1 ? " step" : " steps");
            if (const int wood = w.costOf(me_, g.type).wood * n) what += ", " + std::to_string(wood) + " wood";
        }
        if (isDrawn(g.type) && !st.drawing) what = st.keys ? "Return: where it begins" : g.type == Type::Level ? "Drag over the ground" : "Drag along the line";
        write(ui, what, mouse_ + vec2(st.keys ? 38 : 18, 8) * s, 24 * s, g.allowed ? kBone : kRed);
        if (isDug(g.type) && Map::inside(spot) && w.frozen(spot)) write(ui, "Frozen hard: four times the work", mouse_ + vec2(18, 34) * s, 20 * s, kBlue);
    }
    if (attackMove_ && (st.mouseInside || st.keys)) write(ui, torch_ ? "Set fire where?" : "Attack where?", mouse_ + vec2(18, 8) * s, 22 * s, kRed);
}

void Hud::drawKeys(Ui& ui) {
    const State& st = *state_;
    const float s = st.s;
    const bool mac = engine::macKeys();
    const char *save = mac ? "Cmd S, Cmd O" : "F5, F9", *group = mac ? "Cmd 1-9, 1-9" : "Ctrl 1-9, 1-9", *full = mac ? "Cmd F" : "F11";
    const std::pair<const char*, const char*> left[] = {
        {"Arrows", "carry the ring over the land"}, {"Shift + arrows", "faster"}, {"[  ]", "further away, closer"},
        {"Space", "choose what the ring is on"}, {"Space twice", "everyone of that kind in view"}, {"Shift + Space", "add to those chosen, or take out"},
        {"Return", "go, gather, hunt, help, attack"}, {"Tab", "next person"}, {"Q  W  E", "all gatherers, all hunters, everyone"},
        {".   ,", "next idle person, next idle hunter"}, {"V   H", "next building, the hearth"}, {"Esc, F10", "cancel, menu"}};
    const std::pair<const char*, const char*> right[] = {
        {"N", "point to plants, snares, wood, flint, fish, game"}, {"Shift + N", "the next one of that kind"},
        {"B   D", "build, dig and fence; then the letter on the plan"}, {"Return", "put it down there; a fence: here it begins, there it ends"}, {"A  F  G  S  R", "attack, set fire, stand together, stop, rest"},
        {"Shift + letter", "read what a command does and costs"}, {"Backspace", "go to the last alarm"}, {group, "make a group, choose it"},
        {"Y   U", "what the tribe remembers, and who its people are"}, {"P   +  -", "pause, faster, slower"}, {save, "save, load"}, {full, "full screen"}};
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

// Red and black for what is painted. What is only told is a pale scratch, and may be gone one day.
void Hud::drawWall(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    const vec2 size = vec2(1480, 830) * s, at = (st.screen - size) * 0.5f;
    ui.slab(at, size);
    centred(ui, "What we remember", {st.screen.x / 2, at.y + 68 * s}, 50 * s, kOchre, Font::Title);
    std::vector<const Deed*> show;
    for (const Deed& d : w.player(me_).deeds) show.push_back(&d);
    while (show.size() > 24) {                                      // the wall is full: the oldest that is only told goes first
        auto it = std::find_if(show.begin(), show.end(), [](const Deed* d) { return !d->painted; });
        show.erase(it == show.end() ? show.begin() : it);
    }
    if (show.empty()) centred(ui, "Nothing yet. The rock is bare.", {st.screen.x / 2, at.y + size.y / 2}, 30 * s, kDim);
    for (size_t i = 0; i < show.size(); ++i) {
        const Deed& d = *show[i];
        const uint32_t seed = static_cast<uint32_t>(d.day * 7919 + d.who * 31 + static_cast<int>(d.kind));
        const vec2 cell(at.x + (60 + static_cast<float>(i % 8) * 170) * s, at.y + (100 + static_cast<float>(i / 8) * 208) * s);
        const vec2 off = vec2(static_cast<float>(seed % 17) - 8, static_cast<float>(seed / 17 % 13) - 6) * s;
        const float big = (d.type == Type::Mammoth ? 128.0f : 106.0f) * s;
        const vec2 p = cell + vec2(85 * s - big / 2, 118 * s - big) + off;
        if (d.painted) {
            ui.glyph(glyphOf(d), p + vec2(3, 4) * s, big, vec4(0.05f, 0.02f, 0.01f, 0.8f));
            ui.glyph(glyphOf(d), p, big, seed % 3 ? vec4(0.78f, 0.26f, 0.12f, 1) : vec4(0.90f, 0.62f, 0.26f, 1));
        } else ui.glyph(glyphOf(d), p, big, vec4(0.8f, 0.74f, 0.62f, 0.3f));
        const std::string text = told(d);                           // two lines under each
        size_t cut = text.size() > 17 ? text.rfind(' ', text.size() / 2 + 3) : std::string::npos;
        if (cut == std::string::npos && text.size() > 17) cut = text.find(' ');
        const vec4 ink = d.painted ? kBone : kDim;
        const float mid = cell.x + 85 * s;
        centred(ui, "Day " + std::to_string(d.day), {mid, cell.y + 144 * s}, 17 * s, kDim);
        centred(ui, text.substr(0, cut), {mid, cell.y + 165 * s}, 20 * s, ink);
        if (cut != std::string::npos) centred(ui, text.substr(cut + 1), {mid, cell.y + 186 * s}, 20 * s, ink);
    }
    centred(ui, "Painted deeds stay for good. The pale ones are only told, and the least of them are forgotten.", {st.screen.x / 2 - 240 * s, at.y + size.y - 46 * s}, 22 * s, kDim);
}

// The families, the oldest at the top, and on the right the life of the one that was chosen.
void Hud::drawKin(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    const Player& us = w.player(me_);
    const std::vector<Life>& all = us.lives;
    const vec2 size = vec2(1480, 830) * s, at = (st.screen - size) * 0.5f;
    ui.slab(at, size);
    centred(ui, "Who we are", {at.x + 505 * s, at.y + 68 * s}, 50 * s, kOchre, Font::Title);
    const int n = static_cast<int>(all.size());
    if (!n) return;
    const auto of = [&](int i) -> const Life& { return all[static_cast<size_t>(i)]; };
    // Everybody stands below their parents and beside their partner.
    std::vector<int> row(all.size());
    for (bool moved = true; moved;) {
        moved = false;
        for (int i = 0; i < n; ++i) {
            int r = row[static_cast<size_t>(i)];
            for (const int up : {of(i).mother, of(i).father}) if (up >= 0) r = std::max(r, row[static_cast<size_t>(up)] + 1);
            if (of(i).mate >= 0) r = std::max(r, row[static_cast<size_t>(of(i).mate)]);
            if (r != row[static_cast<size_t>(i)] && r < n) row[static_cast<size_t>(i)] = r, moved = true;
        }
    }
    const int deep = *std::max_element(row.begin(), row.end()), top = std::max(0, deep - 4), rows = deep - top + 1;
    std::vector<float> across(all.size(), 500.0f);
    const float tall = std::min(150.0f, 640.0f / static_cast<float>(rows));
    float face = std::min(76.0f, tall - 50);
    std::vector<std::vector<int>> lines(static_cast<size_t>(rows));
    for (int r = top; r <= deep; ++r) {
        std::vector<int>& line = lines[static_cast<size_t>(r - top)];
        for (int i = 0; i < n; ++i) if (row[static_cast<size_t>(i)] == r) line.push_back(i);
        const auto place = [&](int i) {         // under the parents, or beside whoever has some
            const auto under = [&](const Life& l) -> std::optional<float> {     // of some only one parent is known
                const int one = l.mother >= 0 ? l.mother : l.father, two = l.father >= 0 ? l.father : l.mother;
                if (one < 0) return {};
                return (across[static_cast<size_t>(one)] + across[static_cast<size_t>(two)]) / 2;
            };
            if (const auto own = under(of(i))) return *own;
            if (of(i).mate >= 0) if (const auto theirs = under(of(of(i).mate))) return *theirs + 0.1f;
            return 500.0f;
        };
        std::stable_sort(line.begin(), line.end(), [&](int a, int b) { return place(a) < place(b); });
        for (size_t k = 0; k + 1 < line.size(); ++k) {     // partners move together where they can
            const auto mate = std::find(line.begin() + static_cast<long>(k) + 1, line.end(), of(line[k]).mate);
            if (mate != line.end()) std::rotate(line.begin() + static_cast<long>(k) + 1, mate, mate + 1), ++k;
        }
        const float step = std::min(118.0f, 930.0f / static_cast<float>(line.size()));
        face = std::min(face, step - 10);
        for (size_t k = 0; k < line.size(); ++k) across[static_cast<size_t>(line[k])] = 505 + (static_cast<float>(k) - static_cast<float>(line.size() - 1) / 2) * step;
    }
    const auto spot = [&](int i) { return at + vec2(across[static_cast<size_t>(i)], 150 + static_cast<float>(row[static_cast<size_t>(i)] - top) * tall) * s; };
    if (st.chosen < 0 || st.chosen >= n || row[static_cast<size_t>(st.chosen)] < top) st.chosen = lines[0][0];
    const auto near = [&](int i) { return i == st.chosen || kinship(us, st.chosen, i) != Kin::None; };
    const float half = face * 0.5f * s;
    for (int i = 0; i < n; ++i) {               // who came from whom
        const Life& l = of(i);
        if (row[static_cast<size_t>(i)] < top) continue;
        if (l.mate > i && row[static_cast<size_t>(l.mate)] == row[static_cast<size_t>(i)]) {
            const vec4 ink = near(i) && near(l.mate) ? kOchre : vec4(kOchre.r, kOchre.g, kOchre.b, 0.35f);
            const vec2 a = spot(i), b = spot(l.mate), dip(0, std::abs(a.x - b.x) > 125 * s ? half + 7 * s : 0);
            ui.stroke(a + dip, b + dip, 2.4f * s, 2.4f * s, ink);
        }
        const int one = l.mother >= 0 ? l.mother : l.father, two = l.father >= 0 ? l.father : l.mother;
        if (one < 0 || row[static_cast<size_t>(one)] < top) continue;
        const bool close = i == st.chosen || one == st.chosen || two == st.chosen;
        const vec4 ink = close ? kBone : vec4(kDim.r, kDim.g, kDim.b, 0.30f);
        const vec2 from = std::abs(spot(one).x - spot(two).x) < 125 * s ? (spot(one) + spot(two)) * 0.5f : spot(one), to = spot(i) - vec2(0, half + 2 * s);
        ui.stroke(from + vec2(0, one == two ? half + 24 * s : 3 * s), to, 1.6f * s, 1.6f * s, ink);
    }
    for (int i = 0; i < n; ++i) {
        if (row[static_cast<size_t>(i)] < top) continue;
        const Life& l = of(i);
        const vec2 p = spot(i) - half, box = vec2(2 * half);
        st.choices.push_back({p, box, Act::Life, static_cast<uint32_t>(i)});
        const bool over = st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, box}.has(mouse_);
        ui.rect(p - 3 * s, box + 6 * s, i == st.chosen ? kBone : over ? kOchre : kShade, 12 * s);
        const Entity* e = l.gone ? nullptr : w.bodyOf(me_, i);
        if (!e) {                               // a hand on the wall for the dead, a fire for who sits at another one
            ui.rect(p, box, {0.10f, 0.075f, 0.055f, 1}, 10 * s);
            ui.glyph(l.away ? engine::GlFire : engine::GlHandPrint2, p + half * 0.2f, half * 1.6f, l.away ? vec4(kOchre.r, kOchre.g, kOchre.b, 0.8f) : vec4(0.62f, 0.30f, 0.20f, 0.9f));
        } else if (!drawFace(ui, w, *e, p, 2 * half)) {
            ui.rect(p, box, {0.10f, 0.075f, 0.055f, 1}, 10 * s);
            ui.glyph(glyphOf(w, *e), p + half * 0.2f, half * 1.6f, kBone);
        }
        const std::string name = kNames[l.name];
        const float px = 20 * s;
        const vec2 under(spot(i).x, spot(i).y + half + 19 * s);
        ui.rect({under.x - ui.textWidth(name, px) / 2 - 4 * s, under.y - 16 * s}, {ui.textWidth(name, px) + 8 * s, 21 * s}, {0.07f, 0.05f, 0.035f, 0.85f}, 4 * s);
        centred(ui, name, under, px, i == st.chosen ? kBone : l.gone ? kDim : vec4(0.85f, 0.76f, 0.62f, 1));
        st.regions.push_back({p, box + vec2(0, 24 * s), Act::Life, static_cast<uint32_t>(i)});
    }

    const Life& l = of(st.chosen);
    const Entity* e = l.gone ? nullptr : w.bodyOf(me_, st.chosen);
    const float x = at.x + 1030 * s, wide = 400 * s, low = at.y + 730 * s;
    ui.rect({x - 24 * s, at.y + 40 * s}, {2 * s, 690 * s}, {kDim.r, kDim.g, kDim.b, 0.35f});
    float y = at.y + 84 * s;
    write(ui, kNames[l.name], {x, y}, 46 * s, l.gone ? kDim : kBone, Font::Title);
    y += 34 * s;
    if (const std::string kin = upper(kinOf(us, st.chosen)); !kin.empty()) y = paragraph(ui, kin + ".", {x, y}, wide, 23 * s, kOchre) + 2 * s;
    if (e) y = paragraph(ui, wayOf(*e, w.child(*e)), {x, y}, wide, 21 * s, kDim) + 2 * s;
    y += 14 * s;
    std::vector<std::pair<int, std::string>> told{{l.day, l.came ? l.mate >= 0 && l.day == l.since ? std::string("Came to live with ") + kNames[of(l.mate).name] : "Saw our fire and stayed" : l.mother >= 0 && l.day > 1 ? "Was born" : "Came here with the first of us"}};
    for (const Moment& m : l.story) told.push_back({m.day, sim::told(us, st.chosen, m)});
    if (l.gone && !l.away) told.push_back({l.gone, std::string("Died: ") + (*fate(l.end) ? fate(l.end) : "nobody knows how")});
    const size_t room = static_cast<size_t>(std::max(3.0f, (low - y) / (44 * s))), skip = told.size() > room ? told.size() - room : 0;
    if (skip) { write(ui, "And before that, much more.", {x, y}, 20 * s, kDim); y += 28 * s; }
    for (size_t i = skip; i < told.size() && y < low; ++i) {
        write(ui, "Day " + std::to_string(told[i].first), {x, y}, 20 * s, kDim);
        y = paragraph(ui, told[i].second + ".", {x + 74 * s, y}, wide - 74 * s, 23 * s, l.gone && i + 1 == told.size() ? l.away ? kOchre : kRed : kBone) + 5 * s;
    }
}

// Who goes to the meeting: everybody who has nobody, each with what waits there for them.
void Hud::drawGoers(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s;
    const std::vector<Id> all = w.unmarried(me_);
    std::erase_if(st.goers, [&](Id id) { return std::find(all.begin(), all.end(), id) == all.end(); });
    const int n = static_cast<int>(all.size()), across = std::max(1, n <= 6 ? n : (n + 1) / 2), rows = n > 6 ? 2 : 1;
    const float gap = 20 * s, face = std::min(116 * s, (980 * s - gap * static_cast<float>(across - 1)) / static_cast<float>(across)), high = face + 62 * s;
    const vec2 size(1100 * s, 430 * s + high * static_cast<float>(rows)), at = (st.screen - size) * 0.5f;
    const float mid = st.screen.x / 2, wide = size.x - 120 * s, x = at.x + 60 * s;
    ui.slab(at, size);
    ui.glyph(engine::GlHand, {mid - 40 * s, at.y + 18 * s}, 80 * s, kOchre);
    centred(ui, "Who goes to the meeting?", {mid, at.y + 146 * s}, 50 * s, kOchre, Font::Title);
    const int next = w.meeting().on ? w.day() : w.nextMeeting();
    float y = paragraph(ui, (next == w.day() ? "Today" : "Tomorrow") + std::string(" both tribes sit at one fire at ") + placeOf(w) + ", as they always have in the thaw and in autumn. Whoever goes may find a partner there. Close relatives do not marry, so in time everybody needs somebody from the other fire. Click a face to change your mind about them.",
                        {x, at.y + 192 * s}, wide, 24 * s, kBone) + 14 * s;
    for (int i = 0; i < n; ++i) {
        const Entity& e = *w.find(all[static_cast<size_t>(i)]);
        const int row = i / across, here = std::min(across, n - row * across);
        const vec2 p(mid - (face * static_cast<float>(here) + gap * static_cast<float>(here - 1)) / 2 + static_cast<float>(i - row * across) * (face + gap), y + static_cast<float>(row) * high);
        const bool goes = std::find(st.goers.begin(), st.goers.end(), e.id) != st.goers.end();
        const vec2 box(face, face + 48 * s);
        st.choices.push_back({p, box, Act::Goer, e.id.v});
        const bool over = st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, box}.has(mouse_);
        if (over || goes) ui.rect(p - 5 * s, vec2(face + 10 * s), over ? kBone : kOchre, 16 * s);
        if (!drawFace(ui, w, e, p, face)) { ui.rect(p, vec2(face), {0.10f, 0.075f, 0.055f, 1}, 14 * s); ui.glyph(glyphOf(w, e), p + face * 0.1f, face * 0.8f, kBone); }
        if (!goes) ui.rect(p, vec2(face), {0.03f, 0.02f, 0.015f, 0.62f}, 14 * s);
        if (goes) ui.glyph(engine::GlHand, p + vec2(face - 30 * s, -10 * s), 42 * s, kShade), ui.glyph(engine::GlHand, p + vec2(face - 32 * s, -12 * s), 42 * s, kMoss);
        if (e.type == Type::Hunter) ui.glyph(engine::GlHunter, p + vec2(face - 34 * s, face - 34 * s), 32 * s, goes ? kBone : kDim);
        const std::string hope = e.sick ? "ill now" : e.downed() ? "badly hurt" : !w.player(me_).met ? "who knows?" : w.suits(e) ? std::to_string(w.suits(e)) + " might suit" : "nobody suits";
        centred(ui, kNames[e.name], {p.x + face / 2, p.y + face + 25 * s}, 23 * s, goes ? kBone : kDim, Font::Title);
        centred(ui, hope, {p.x + face / 2, p.y + face + 45 * s}, 18 * s, goes && w.suits(e) ? kMoss : kDim);
        st.regions.push_back({p, box, Act::Goer, e.id.v});
    }
    const auto choice = [&](const std::string& label, float centre, Act act, uint32_t arg, bool can) {
        const vec2 b = vec2(420, 60) * s, p(centre - b.x / 2, at.y + size.y - 92 * s);
        if (can) st.choices.push_back({p, b, act, arg});
        const bool over = can && (st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, b}.has(mouse_));
        ui.rect(p, b, over ? vec4(0.45f, 0.30f, 0.14f, 0.95f) : vec4(0.02f, 0.01f, 0, 0.55f));
        ui.frame(p, b, kDim, std::max(1.0f, 2 * s));
        centred(ui, label, {centre, p.y + 40 * s}, 27 * s, can ? kBone : kDim, Font::Title);
        if (can) st.regions.push_back({p, b, act, arg});
    };
    // What will happen, whichever way this is closed: nothing else has to be done.
    const size_t go = st.goers.size();
    const std::string who = go < 4 ? namesOf(w, st.goers) : go == all.size() ? "All " + std::to_string(go) : "These " + std::to_string(go);
    const char* when = w.meeting().on ? "at once" : next == w.day() ? "this morning" : "tomorrow morning";
    centred(ui, go ? who + (go == 1 ? " sets out " : " set out ") + when + ", all by themselves, and come" + (go == 1 ? "s" : "") + " home in the evening." : "Nobody goes this time.", {mid, at.y + size.y - 118 * s}, 26 * s, go ? kMoss : kDim);
    if (!go) { choice("So be it", mid, Act::ToMeet, 1, true); return; }
    choice(go < 3 ? "Send " + namesOf(w, st.goers) : go == all.size() ? "Send them all" : "Send these " + std::to_string(go), mid - 225 * s, Act::ToMeet, 0, true);
    choice("Send nobody", mid + 225 * s, Act::ToMeet, 1, true);
}

// The meeting is over: who has found whom and where they live now, and of everybody else who was to go why they come home alone.
void Hud::drawOutcome(Ui& ui, const World& w) {
    State& st = *state_;
    const float s = st.s, face = 84 * s, row = 104 * s;
    const std::vector<Outcome> all = outcomeOf(w, me_);
    const vec2 size(1060 * s, 340 * s + row * static_cast<float>(all.size())), at = (st.screen - size) * 0.5f;
    const float mid = st.screen.x / 2, wide = size.x - 120 * s, x = at.x + 60 * s;
    ui.slab(at, size);
    ui.glyph(engine::GlDance, {mid - 36 * s, at.y + 20 * s}, 72 * s, kOchre);
    centred(ui, "The meeting is over", {mid, at.y + 124 * s}, 27 * s, kDim, Font::Title);
    centred(ui, outcomeTitle(all), {mid, at.y + 170 * s}, 46 * s, kOchre, Font::Title);
    float y = at.y + 196 * s;
    for (const Outcome& o : all) {
        const bool couple = o.kind == Outcome::Came || o.kind == Outcome::Left;
        const size_t shown = std::min<size_t>(o.who.size(), 4);
        float px = x;
        for (size_t i = 0; i < shown; ++i) {
            const Entity* e = w.find(o.who[i]);
            if (!e) ui.glyph(engine::GlHandPrint2, {px, y}, face, {0.55f, 0.55f, 0.55f, 0.9f});
            else if (!drawFace(ui, w, *e, {px, y}, face)) ui.rect({px, y}, vec2(face), {0.10f, 0.075f, 0.055f, 1}, 12 * s), ui.glyph(glyphOf(w, *e), vec2(px, y) + face * 0.1f, face * 0.8f, kBone);
            px += face + (couple ? 4 : 10) * s;
        }
        const float from = std::max(px + 14 * s, x + 2 * face + 18 * s), room = x + wide - from;
        const bool two = ui.textWidth(o.text, 26 * s) > room;
        paragraph(ui, o.text, {from, y + (two ? 38 : 52) * s}, room, 26 * s, o.kind == Outcome::Came ? kMoss : o.kind == Outcome::Left ? kOchre : kBone);
        y += row;
    }
    const int next = w.nextMeeting();
    centred(ui, "Everybody walks home by themselves and is back in the evening." + (next ? std::string(" The next meeting is ") + (next % 6 ? "in autumn." : "in the thaw.") : ""), {mid, y + 26 * s}, 23 * s, kDim);
    const vec2 b = vec2(300, 60) * s, p(mid - b.x / 2, at.y + size.y - 88 * s);
    st.choices.push_back({p, b, Act::Continue});
    const bool over = st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, b}.has(mouse_);
    ui.rect(p, b, over ? vec4(0.45f, 0.30f, 0.14f, 0.95f) : vec4(0.02f, 0.01f, 0, 0.55f));
    ui.frame(p, b, kDim, std::max(1.0f, 2 * s));
    centred(ui, std::any_of(all.begin(), all.end(), [](const Outcome& o) { return o.kind == Outcome::Came || o.kind == Outcome::Left; }) ? "Good" : "So be it", {mid, p.y + 40 * s}, 27 * s, kBone, Font::Title);
    st.regions.push_back({p, b, Act::Continue});
}

// The meeting: whether the two who have found each other may stay together, and with whom.
void Hud::drawTalk(Ui& ui, const World& w) {
    State& st = *state_;
    if (st.talk == State::Talk::Invited) { drawGoers(ui, w); return; }
    if (st.talk == State::Talk::Over) { drawOutcome(ui, w); return; }
    const float s = st.s;
    const Meeting& m = w.meeting();
    const Entity *ours = w.find(m.one), *theirs = w.find(m.two);
    if (!ours || !theirs) return;
    const vec2 size = vec2(900, 580) * s, at = (st.screen - size) * 0.5f;
    const float mid = st.screen.x / 2, wide = size.x - 120 * s, x = at.x + 60 * s;
    ui.slab(at, size);
    auto choice = [&](const std::string& label, vec2 centre, float width, Act act, uint32_t arg, bool can = true) {
        const vec2 b = vec2(width, 60) * s, p = centre - b / 2.0f;
        st.choices.push_back({p, b, act, arg});
        const bool over = can && (st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, b}.has(mouse_));
        ui.rect(p, b, over ? vec4(0.45f, 0.30f, 0.14f, 0.95f) : vec4(0.02f, 0.01f, 0, 0.55f));
        ui.frame(p, b, kDim, std::max(1.0f, 2 * s));
        centred(ui, label, {centre.x, p.y + 40 * s}, 27 * s, can ? kBone : kDim, Font::Title);
        st.regions.push_back({p, b, act, arg});
    };
    const std::string a = kNames[ours->name], b = kNames[theirs->name];
    const float face = 150 * s;
    for (const auto& [e, left] : {std::pair{ours, true}, std::pair{theirs, false}}) {
        const vec2 p(mid + (left ? -face - 14 * s : 14 * s), at.y + 30 * s);
        if (!drawFace(ui, w, *e, p, face)) { ui.rect(p, vec2(face), {0.10f, 0.075f, 0.055f, 1}, 14 * s); ui.glyph(glyphOf(w, *e), p + face * 0.1f, face * 0.8f, kBone); }
    }
    centred(ui, a + " and " + b, {mid, at.y + 236 * s}, 50 * s, kOchre, Font::Title);
    const Player& us = w.player(me_);
    const std::string kin = farewell(us, ours->life);
    float y = paragraph(ui, "They want to live together. " + a + (kin.empty() ? "" : ", " + kin + ",") + " is ours" + (ours->type == Type::Hunter ? " and a hunter" : "") + ". " + b + " is from the neighbours" + (theirs->type == Type::Hunter ? " and a hunter" : "") + ".", {x, at.y + 282 * s}, wide, 25 * s, kBone) + 8 * s;
    const bool come = w.canWed(m.two) == Deny::None, go = w.canWed(m.one) == Deny::None;
    const std::string turn = !come ? whyNotWed(w, m.two, me_) : !go ? whyNotWed(w, m.one, me_) : us.took < 0 ? "Last time one of ours went to them." : "One tribe wins a pair of hands, the other loses one. Next time it is the other way round.";
    y = paragraph(ui, turn + " As long as somebody lives over there who belongs to us, nobody comes from there to steal.", {x, y}, wide, 25 * s, kDim);
    const float low = at.y + size.y - 144 * s;
    choice(b + " comes to us", {mid - 200 * s, low}, 380, Act::Wed, 1, come);
    choice(a + " goes to them", {mid + 200 * s, low}, 380, Act::Wed, 2, go);
    choice("Let them decide", {mid - 200 * s, low + 70 * s}, 380, Act::Continue, 0);
    choice("No", {mid + 200 * s, low + 70 * s}, 380, Act::Wed, 0);
}

void Hud::drawOverlay(Ui& ui, const World& w) {
    State& st = *state_;
    if (!st.modal() || hush) return;
    const float s = st.s;
    const Player& pl = w.player(me_);
    auto chosen = [&](vec2 p, vec2 b, Act act) {   // under the mouse, or reached with the arrows
        st.choices.push_back({p, b, act});
        return st.keys ? st.choices.size() - 1 == st.focus : st.mouseInside && Region{p, b}.has(mouse_);
    };
    auto choice = [&](const std::string& label, vec2 centre, float wide, Act act, uint32_t arg = 0) {
        const vec2 b = vec2(wide, 56) * s, p = centre - b / 2.0f;
        const bool over = chosen(p, b, act);
        ui.rect(p, b, over ? vec4(0.45f, 0.30f, 0.14f, 0.95f) : vec4(0.02f, 0.01f, 0, 0.55f));
        ui.frame(p, b, kDim, std::max(1.0f, 2 * s));
        centred(ui, label, {centre.x, p.y + 38 * s}, 28 * s, kBone, Font::Title);
        st.regions.push_back({p, b, act, arg});
    };
    if (st.title && !st.help) {
        st.regions.push_back({{0, 0}, st.screen});
        // Painted on the wall of the cave, see Tableau::Cave. The places are those of a picture 1600 by 900, which the eye of the theatre keeps in the middle.
        const float u = std::min(st.screen.y, st.screen.x / 1.62f) / 900;
        auto wall = [&](float x, float y) { return st.screen * 0.5f + vec2(x - 800, y - 450) * u * onRock.z + vec2(onRock); };
        const vec4 coal{0.050f, 0.034f, 0.028f, 0.95f}, ochre{0.42f, 0.085f, 0.030f, 0.97f};
        ui.painted("Ensemble", wall(50, 306) + vec2(2.2f, 2.6f) * u, 95 * u, {0.95f, 0.74f, 0.44f, 0.30f}, 1.15f);
        ui.painted("Ensemble", wall(50, 306), 95 * u, coal, 1.2f);
        for (int i = 0; i < 23; ++i) {      // a row of dots, the oldest sign there is
            const vec2 p = wall(58 + static_cast<float>(i) * 24.5f, 344 + 4 * std::sin(static_cast<float>(i) * 1.7f));
            ui.stroke(p, p + vec2(1.5f, 0.5f) * u, 7.0f * u, 6.2f * u, ochre);
        }
        float y = 420;
        auto item = [&](const char* label, Act act) {
            const vec2 p = wall(56, y - 44), b = vec2(330, 60) * u;
            const bool over = chosen(p, b, act);
            if (over) ui.glyph(engine::GlHand, wall(46, y - 52), 66 * u, ochre);
            ui.painted(label, wall(over ? 122 : 62, y), 33 * u, over ? ochre : coal, over ? 1.5f : 1.3f);
            st.regions.push_back({p, b, act});
            y += 62;
        };
        if (st.canContinue) item("Continue", Act::Newest);
        item("The crossing", Act::Crossing);
        item("New valley", Act::NewValley);
        item(gentle ? "Gentle winter" : "Hard winter", Act::Winters);
        item("Quit", Act::Quit);
        return;
    }
    const bool ended = st.ending != Ending::None && !st.endingDismissed, bare = onStage && ended && !st.wall && !st.help;
    if (!bare) ui.rect({0, 0}, st.screen, {0.03f, 0.02f, 0.01f, 0.6f});
    st.regions.push_back({{0, 0}, st.screen});
    if (st.help) { drawKeys(ui); return; }
    if (st.wall) {
        if (st.kin) drawKin(ui, w);
        else drawWall(ui, w);
        choice(st.kin ? "What happened" : "Who we are", {st.screen.x / 2 + (st.kin ? 375 : 380) * s, st.screen.y / 2 + 362 * s}, 220, st.kin ? Act::Wall : Act::Kin);
        choice("Back", {st.screen.x / 2 + 590 * s, st.screen.y / 2 + 362 * s}, 180, Act::Continue);
        return;
    }
    const bool won = st.ending != Ending::Defeat, crossing = w.map().kind == Land::Crossing;
    const int days = w.day() - (crossing ? 1 : 0);
    const std::string came = st.ending == Ending::Endured ? std::to_string(pl.pop) + (pl.pop == 1 ? " has" : " have") + " lived through the winter at " + std::to_string(kNorth[w.north()].latitude) + "\u00b0 north, on day " + std::to_string(days)
                           : crossing ? (won ? std::to_string(pl.pop) + (pl.pop == 1 ? " has" : " have") + " come through, on day " + std::to_string(days)
                                             : "They came " + std::to_string(pl.farthest) + "% of the way, and it ended on day " + std::to_string(days))
                                      : std::to_string(days) + (days == 1 ? " day lived, " : " days lived, ") + std::to_string(pl.births) + (pl.births == 1 ? " child born" : " children born") + (w.north() ? ", " + std::to_string(kNorth[w.north()].latitude) + "\u00b0 north" : "");
    const size_t dawns = won ? 0 : std::min<size_t>(mornings.size(), 3);
    if (bare) {     // the last picture needs no panel: it grows darker, and one name after the other is painted over it
        if (st.saidAt < 0) st.saidAt = st.time;
        auto shown = [&](float after) { const float k = std::clamp((st.time - st.saidAt - after) / 1.1f, 0.0f, 1.0f); return k * k * (3 - 2 * k); };
        auto faint = [](vec4 c, float a) { return vec4(vec3(c), c.a * a); };
        const float mid = st.screen.x / 2, top = st.screen.y * 0.125f, bottom = st.screen.y * 0.875f;       // the picture, see Show
        ui.rect({0, 0}, st.screen, {0.020f, 0.012f, 0.008f, 0.60f * shown(0)});
        centred(ui, came, {mid, top + 66 * s}, 32 * s, faint(kBone, shown(0.3f)));
        const std::string why = won ? "" : whatEndedThem(pl);
        if (!why.empty()) centred(ui, why, {mid, top + 98 * s}, 25 * s, faint(kOchre, shown(0.5f)));
        const size_t n = std::min<size_t>(pl.fallen.size(), 20), across = n <= 5 ? n : n <= 8 ? 4 : 5, rows = across ? (n + across - 1) / across : 1;
        const float more = why.empty() ? 0 : 22 * s, low = bottom - (dawns ? 142 : 82) * s, step = std::min(112 * s, (low - top - 150 * s - more) / static_cast<float>(rows)), first = (top + 140 * s + more + low - step * static_cast<float>(rows)) / 2;
        centred(ui, n ? "We remember" : "Nobody was lost", {mid, top + 112 * s + more}, 26 * s, faint(kBone, 0.7f * shown(0.8f)));
        for (size_t i = 0; i < n; ++i) {
            const size_t row = i / across, here = std::min(across, n - row * across);
            const float x = mid + (static_cast<float>(i % across) - static_cast<float>(here - 1) / 2) * 290 * s, y = first + step * static_cast<float>(row) + 48 * s, a = shown(1.3f + 0.45f * static_cast<float>(i));
            const Life& l = pl.lives[static_cast<size_t>(pl.fallen[i])];
            const char* name = kNames[l.name];
            ui.painted(name, {x - ui.paintedWidth(name, 40 * s) / 2, y}, 40 * s, {0.86f, 0.45f, 0.18f, a}, 1.15f);
            const std::string known = step > 88 * s ? farewell(pl, pl.fallen[i]) : "";
            if (!known.empty()) centred(ui, known, {x, y + 27 * s}, 22 * s, faint(kBone, 0.95f * a));
            centred(ui, fate(l.end), {x, y + (known.empty() ? 28 : 48) * s}, 20 * s, faint(kBone, 0.6f * a));
        }
        for (size_t i = 0; i < dawns; ++i) choice(mornings[i], {mid + (static_cast<float>(i) - static_cast<float>(dawns - 1) / 2) * 262 * s, bottom - 108 * s}, 250, Act::Morning, static_cast<uint32_t>(i));
        choice(won ? "Stay a while" : "Begin again", {mid - 250 * s, bottom - 42 * s}, 220, won ? Act::Continue : Act::Again);
        choice("Our story", {mid, bottom - 42 * s}, 220, Act::Wall);
        choice("Quit", {mid + 250 * s, bottom - 42 * s}, 220, Act::Quit);
        return;
    }
    if (st.talk != State::Talk::None) { drawTalk(ui, w); return; }
    const vec2 size = vec2(st.elders ? 900 : ended ? 860 : 520, st.elders ? 640 : ended ? 760 : st.toolAge ? 340 : 686) * s, at = (st.screen - size) * 0.5f;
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
        ui.glyph(won ? engine::GlDance : engine::GlSkull, {mid - 70 * s, at.y + 20 * s}, 140 * s, won ? kOchre : kDim);
        centred(ui, st.ending == Ending::Arrived ? "The good land" : st.ending == Ending::Endured ? "The sun is back" : won ? "The valley is yours" : "The fire has gone cold", {mid, at.y + 215 * s}, 58 * s, won ? kOchre : kRed, Font::Title);
        centred(ui, came, {mid, at.y + 262 * s}, 28 * s, kBone);
        if (!won) centred(ui, whatEndedThem(pl), {mid, at.y + 290 * s}, 22 * s, kOchre);
        float y = at.y + 322 * s;
        if (pl.fallen.empty()) centred(ui, "Nobody was lost.", {mid, y}, 28 * s, kMoss);
        else {
            centred(ui, "We remember", {mid, y}, 30 * s, kDim, Font::Title);
            const size_t cols = 4;
            for (size_t i = 0; i < pl.fallen.size() && i < 20; ++i) {
                const float cx = mid + (static_cast<float>(i % cols) - 1.5f) * 200 * s, cy = y + (38 + static_cast<float>(i / cols) * 50) * s;
                const Life& l = pl.lives[static_cast<size_t>(pl.fallen[i])];
                const std::string known = farewell(pl, pl.fallen[i]);
                centred(ui, kNames[l.name], {cx, cy}, 25 * s, kBone);
                centred(ui, known.empty() ? fate(l.end) : known, {cx, cy + 20 * s}, 18 * s, kDim);
            }
        }
        if (won) {
            button("Stay a while", mid - 250 * s, Act::Continue);
            button("Our story", mid, Act::Wall);
            button("Quit", mid + 250 * s, Act::Quit);
        } else {
            const float low = at.y + size.y - 142 * s;
            for (size_t i = 0; i < dawns; ++i) choice(mornings[i], {mid + (static_cast<float>(i) - static_cast<float>(dawns - 1) / 2) * 262 * s, low}, 250, Act::Morning, static_cast<uint32_t>(i));
            button("Begin again", mid - 250 * s, Act::Again);
            button("Our story", mid, Act::Wall);
            button("Quit", mid + 250 * s, Act::Quit);
        }
    } else if (st.elders && w.map().kind == Land::Valley) {         // what it is all about, once and for all
        ui.glyph(engine::GlFire, {mid - 50 * s, at.y + 18 * s}, 100 * s, kOchre);
        centred(ui, "Keep the fire burning", {mid, at.y + 168 * s}, 52 * s, kOchre, Font::Title);
        float y = at.y + 218 * s;
        for (const std::string& line : eldersSay(w))
            y = paragraph(ui, line, {at.x + 50 * s, y}, size.x - 100 * s, 25 * s, kBone) + 14 * s;
        button("To the fire", mid, Act::Continue);
    } else if (st.elders) {
        ui.glyph(engine::GlFire, {mid - 50 * s, at.y + 18 * s}, 100 * s, kOchre);
        centred(ui, "This land is dying", {mid, at.y + 168 * s}, 52 * s, kOchre, Font::Title);
        float y = at.y + 218 * s;
        for (const std::string& line : eldersSay(w))
            y = paragraph(ui, line, {at.x + 50 * s, y}, size.x - 100 * s, 25 * s, kBone) + 14 * s;
        button("We go", mid, Act::Continue);
    } else if (st.toolAge) {
        ui.glyph(engine::GlToolAge, {mid - 55 * s, at.y + 18 * s}, 110 * s, kOchre);
        centred(ui, "The Tool Age", {mid, at.y + 178 * s}, 52 * s, kOchre, Font::Title);
        centred(ui, "What your people know will outlive them.", {mid, at.y + 222 * s}, 26 * s, kBone);
        button("Continue", mid, Act::Continue);
    } else {
        centred(ui, "Paused", {mid, at.y + 80 * s}, 52 * s, kBone, Font::Title);
        choice("Resume", {mid, at.y + 140 * s}, 440, Act::Resume);
        choice(engine::macKeys() ? "Save  (Cmd S)" : "Save  (F5)", {mid - 113 * s, at.y + 212 * s}, 214, Act::Save);
        choice(engine::macKeys() ? "Load  (Cmd O)" : "Load  (F9)", {mid + 113 * s, at.y + 212 * s}, 214, Act::Load);
        choice(sound ? "Sound is on  (M)" : "Sound is off  (M)", {mid, at.y + 284 * s}, 440, Act::Sound);
        choice(wheel == Wheel::Guess ? "Wheel zooms, touchpad slides" : wheel == Wheel::Slide ? "Scrolling always slides" : "Scrolling always zooms",
               {mid, at.y + 356 * s}, 440, Act::Wheel);
        choice(scenes ? "Great moments are shown" : "Great moments are not shown", {mid, at.y + 428 * s}, 440, Act::Scenes);
        choice("What the elders say", {mid, at.y + 500 * s}, 440, Act::Elders);
        choice("Begin again", {mid - 113 * s, at.y + 572 * s}, 214, Act::Again);
        choice("Quit", {mid + 113 * s, at.y + 572 * s}, 214, Act::Quit);
        centred(ui, engine::kBrowser ? "Saved every minute, in this browser.  / shows the keys" : "Saved every morning and when you quit.  / shows the keys",
                {mid, at.y + 644 * s}, 21 * s, kDim);
    }
}

}  // namespace game
