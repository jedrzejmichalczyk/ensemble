// Controls follow Age of Empires: select with the left button, order with the right. The screen is
// painted afresh every frame (hud_draw.cpp) and remembers what it drew, so that clicks on it never reach the world.
#include <cmath>
#include <span>
#include "game/hud_state.h"
#include "game/words.h"

namespace game {
namespace {

std::string nameOf(const World& w, Id id) {
    const Entity* e = w.find(id);
    return e ? kNames[e->name] : "Someone";
}
std::string goods(Type sign) { return sign == Type::Tree ? " wood" : sign == Type::Flint ? " flint" : " food"; }

}  // namespace

Hud::Hud(int player) : me_(player), state_(std::make_shared<State>()) { view_.player = player; }

void Hud::showTitle(bool canContinue) {
    state_->title = paused = true;
    state_->canContinue = canContinue;
}
void Hud::showWall() { state_->wall = paused = true; state_->kin = false; }
void Hud::showKin(int life) { state_->wall = state_->kin = paused = true; if (life >= 0) state_->chosen = life; }
void Hud::showElders() { state_->elders = paused = true; }
int Hud::pace() const { return state_->dream > kTicksPerSecond ? 12 : speed; }
bool Hud::onTitle() const { return state_->title; }
bool Hud::deciding() const { return paused || state_->modal() || state_->placing != Type::None || attackMove_ || dragging_ || state_->buildMenu || state_->digMenu || state_->wayMenu; }
bool Hud::atEnd() const { return state_->ending != Ending::None && !state_->endingDismissed; }
void Hud::note(const World& w, const char* text) { say(w, text, kDim); }

// --- news -------------------------------------------------------------------------------------

void Hud::say(const World& w, std::string text, vec4 color, const sim::Vec2* at, bool grave) {
    if (!messages_.empty() && !grave)
        if (Message& last = messages_.back(); last.text == text && last.age < 2.5f && !last.grave) {        // said again: not a second line
            last.age = 0, last.tick = w.now(), last.hasPlace = at != nullptr, last.place = at ? flat(*at) : vec2(0);
            return;
        }
    Message m{std::move(text), 0, color, at != nullptr, at ? flat(*at) : vec2(0), w.now(), grave};
    messages_.push_back(std::move(m));
    while (messages_.size() > 5) {
        const auto it = std::find_if(messages_.begin(), messages_.end(), [](const Message& x) { return !x.grave; });
        messages_.erase(it == messages_.end() ? messages_.begin() : it);
    }
}

void Hud::reply(const World& w, std::string text) {
    std::erase_if(messages_, [](const Message& m) { return m.reply; });
    say(w, std::move(text), kBone);
    messages_.back().reply = true;
    tap_ = Tap::Light;
}

void Hud::touch(vec2 at, vec2 size, bool refused) {
    state_->touches.push_back({at, size, refused});
    tap_ = refused ? Tap::Refused : Tap::Light;
}

void Hud::spend(const World& w, const Cost& c, Id where, int times) {
    const Entity* at = w.find(where);
    if (!at) at = w.campOf(me_);
    if (!at || !times) return;
    float wait = 0;
    const auto one = [&](int n, int glyph) {
        if (!n) return;
        state_->gains.push_back({at->pos, (times > 0 ? "-" : "+") + std::to_string(n * std::abs(times)), glyph, wait});
        wait -= 0.45f;
    };
    one(c.food, engine::GlFood), one(c.wood, engine::GlWood), one(c.stone, engine::GlStone), one(c.parts.hide, engine::GlHides), one(c.parts.fur, engine::GlFur);
    one(c.parts.bone, engine::GlBone), one(c.parts.ivory, engine::GlTusk), one(c.parts.fat, engine::GlFat);
}

// What the meal took out of the stores: in words, and rising one after the other from the fire.
std::string Hud::supper(const World& w) {
    State& st = *state_;
    const Player& pl = w.player(me_);
    const int now[] = {pl.food, pl.berries, pl.roots, pl.nuts, pl.dried, pl.parts.fat, pl.raw};
    constexpr const char* what[] = {" cooked meat", " berries", " roots", " nuts", " dried meat", " fat", " raw meat"};
    constexpr int glyph[] = {engine::GlRaw, engine::GlFood, engine::GlRoot, engine::GlNut, engine::GlDried, engine::GlFat, engine::GlRaw};
    const Entity* fire = nullptr;
    for (const Entity& e : w.entities()) if (e.type == Type::Hearth && e.owner == me_) fire = &e;
    std::string text;
    float wait = 0;
    for (size_t i = 0; i < 7; ++i) {
        const int n = st.larder[i] - now[i];
        if (n <= 0) continue;
        text += (text.empty() ? "" : ", ") + std::to_string(n) + what[i];
        if (fire) st.gains.push_back({fire->pos, "-" + std::to_string(n), glyph[i], wait});
        wait -= 0.7f;
    }
    return text;
}

static std::string present(Type sign) {
    const Gift g = giftOf(sign);
    return g == Gift::Beads ? "a strand of beads" : g == Gift::Furs ? "furs" : "food";
}

// A gift leaves with somebody who has a long way to go, a child takes days, a painter first looks for ochre: whoever has pressed a button must not have to
// wait for the outcome to learn that they were understood. So every order is answered at once, even while the game stands still.
void Hud::answer(const World& w, const Command& c, size_t since) {
    State& st = *state_;
    const Entity* who = nullptr, *site = nullptr;
    Id placed;
    std::vector<Id> off;                                            // who does not go to the meeting now
    int laid = 0;
    bool refused = false;
    const std::vector<Event>& events = w.events();
    for (size_t i = since; i < events.size(); ++i) {
        const Event& e = events[i];
        if (e.player != me_) continue;
        if (e.kind == Event::Willing) who = w.find(e.who);
        if (e.kind == Event::CalledOff) off.push_back(e.who);
        if (e.kind == Event::Placed) site = w.find(placed = e.who), laid = e.value;
        if (e.kind != Event::Denied) continue;
        const Deny why = static_cast<Deny>(e.value);
        const bool advice = why == Deny::Far || why == Deny::Frozen || c.kind == Command::Target || laid;        // they do it all the same
        refused |= !advice;
        say(w, reason(why, w.player(me_), {}), advice ? kDim : kRed);
    }
    st.heard = events.size();
    if (!off.empty()) say(w, namesOf(w, off) + (off.size() == 1 ? " does" : " do") + " as you say, and will not go to the meeting any more", kOchre);
    if (refused) { tap_ = Tap::Refused; return; }
    const Id house = c.units.empty() ? Id{} : c.units[0];
    const Entity* b = w.find(house);
    const Player& us = w.player(me_);
    const sim::Vec2* where = who ? &who->pos : nullptr;
    const std::string name = who ? nameOf(w, who->id) : "Somebody";
    const auto them = [&](auto&& wanted, const char* one, const char* many) {      // "Ull goes", "3 people go"
        std::vector<Id> all;
        for (const Id id : c.units) if (const Entity* e = w.find(id); e && isHuman(e->type) && !e->downed() && wanted(*e)) all.push_back(id);
        return all.empty() ? std::string() : all.size() == 1 ? nameOf(w, all[0]) + one : std::to_string(all.size()) + " people" + many;
    };
    const auto all = [](const Entity&) { return true; };
    switch (c.kind) {
        case Command::Give: {
            const Gift g = giftOf(c.type);
            const Cost cost = giftCost(g);
            say(w, name + " sets out for the neighbours with " + (g == Gift::Beads ? "a strand of beads" : g == Gift::Furs ? std::to_string(cost.parts.fur) + " furs" : std::to_string(cost.food) + " food"), kMoss, where);
            if (g == Gift::Beads) { if (b) st.gains.push_back({b->pos, "-1", engine::GlBeads}); }
            else spend(w, cost, house);
            break;
        }
        case Command::Beads: say(w, name + " sits down by the fire to string beads", kMoss, where), spend(w, kBeadCost, house); break;
        case Command::Paint: say(w, name + " mixes ochre with fat and goes to paint", kMoss, where), spend(w, {0, 0, 0, {.fat = 5}}, house); break;
        case Command::Kindle: say(w, name + " goes to set the grass alight", kOchre, where); break;
        case Command::Shift: say(w, name + " goes to lay the fire at its new place", kMoss, where); break;
        case Command::Train:
            if (!b) break;
            spend(w, def(c.type).cost, house);
            if (c.type == Type::Hunter) say(w, name + " goes to learn the spear", kMoss, where);
            else say(w, b->queue.size() < 2 ? "A child is on the way" : "Another child is on the way, after those before it: " + std::to_string(b->queue.size()) + " are awaited", kMoss, &b->pos);
            break;
        case Command::Research:
            if (!b) break;
            spend(w, def(c.tech).cost, house);
            say(w, std::string(b->queue.size() < 2 ? "They begin to work it out: " : "They will work it out next: ") + def(c.tech).name, kMoss, &b->pos);
            break;
        case Command::CancelJob: say(w, "Given up. What it has cost is back in the stores.", kBone, b ? &b->pos : nullptr); break;
        case Command::Call: say(w, us.called == w.day() ? "This evening everybody comes to the fire" : "They need not come. The work goes on.", kMoss, b ? &b->pos : nullptr); break;
        case Command::Lamps: say(w, us.saveFat ? "The fat is kept for eating. The lamps stay dark." : "The lamps may burn fat again", kMoss); break;
        case Command::Lay:
            if (b) say(w, (c.type == Type::Hunter ? "A spear goes into the grave of " : "A strand of beads goes into the grave of ") + std::string(kNames[b->name]), kMoss, &b->pos);
            if (c.type == Type::Hunter) spend(w, kGraveSpear, house);
            break;
        case Command::TakeDown: {
            const Entity* old = w.find(c.target);
            const std::string what = old ? "the " + lower(def(old->type).name) : "";
            if (!old || old->type == Type::None) say(w, "Given up. All that was meant for it is free again.", kBone);
            else if (!old->undone) say(w, upper(what) + " stays", kMoss, &old->pos);
            else say(w, name + (old->type == Type::Campfire ? " goes to put out the fire" : c.type != Type::None ? " goes to take the whole line down" : " goes to take down " + what), kMoss, where);
            break;
        }
        case Command::Build: {
            if (!site) break;
            const Type t = site->type;
            const std::string what = t == Type::Snare ? "set a snare" : t == Type::Level ? "level the ground" : t == Type::Ditch ? "dig the ditch" : t == Type::Campfire ? "light a campfire" : isDug(t) ? "dig the " + lower(def(t).name) : "build the " + lower(def(t).name);
            const std::string go = them([](const Entity& e) { return e.task == Task::Build; }, " goes to ", " go to ");
            say(w, go.empty() ? "The place is marked. Nobody has gone there yet." : go + what, kMoss, &site->pos);
            spend(w, site->paid, placed, laid);
            break;
        }
        case Command::Stop: if (const std::string go = them(all, " stops", " stop"); !go.empty()) say(w, go, kBone); break;
        case Command::Rest: if (const std::string go = them(all, " goes to rest", " go to rest"); !go.empty()) say(w, go, kBone); break;
        case Command::Hold: if (const std::string go = them(all, " stands fast, spear planted", " stand together, spears planted"); !go.empty()) say(w, go, kBone); break;
        case Command::Wed: if (c.units.empty()) say(w, "They go home, each to their own fire", kBone); break;
        default: break;             // Move, Target, AttackMove, Seals and Rally: they answer themselves, and a mark lies where they go. Meet has been said by the picture that asked.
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
        st.quiet = w.now() + 20 * kTicksPerSecond;
        st.alert = flat(e.at);
    };
    if (const int about = w.soonMeeting(); about && st.meetingOn != about * 2 + w.meeting().on) {        // told from what is, not from what has just happened: a loaded game has to ask as well
        const Meeting& m = w.meeting();
        st.meetingOn = about * 2 + m.on;
        const std::string when = (about == w.day() ? "Today" : "Tomorrow") + std::string(" both tribes meet at ") + placeOf(w) + ".";
        if (m.said[me_] == about || (m.on && w.wentToMeet(me_))) {}
        else if (!w.willing(3 - me_)) say(w, when + " The neighbours will not come: they have not forgotten what was done to them.", kRed, &m.at, true);
        else if (w.unmarried(me_).empty()) say(w, when + " We have nobody to send.", kDim, &m.at);
        else st.invited = true;
    }
    if (const Meeting& m = w.meeting(); m.asking() && st.asked != m.until) {        // by when they want to know: the same two may ask again half a year later
        st.asked = m.until;
        st.talk = State::Talk::Asked;
        paused = true;
    }
    if ((st.invited || st.talk == State::Talk::Invited) && (!w.soonMeeting() || w.unmarried(me_).empty())) {      // nobody left whom one could send, while the question was waiting
        st.invited = false;
        if (st.talk == State::Talk::Invited) st.talk = State::Talk::None, paused = st.modal();
    }
    if (st.invited && w.meeting().said[me_] == w.soonMeeting()) st.invited = false;
    if (st.talk == State::Talk::Asked && !w.meeting().asking()) st.talk = State::Talk::None, paused = st.modal();
    if (st.invited && !st.modal() && w.now() >= st.quiet) askWhoGoes(w);
    if (st.over && (w.meeting().on || w.meeting().day != w.day())) st.over = false;      // yesterday's news
    if (st.over && !st.modal() && (w.now() >= st.quiet || w.now() >= st.overBy)) st.over = false, st.talk = State::Talk::Over, st.focus = 0, paused = true;
    const sim::Vec2 home = homeOf(w, me_);
    size_t old = std::exchange(st.heard, 0);
    for (const Event& e : w.events()) {
        const bool answered = old > 0 && old--;
        if (answered && e.kind == Event::Denied) continue;
        if (e.kind == Event::PlayerFallen) {
            if (st.ending == Ending::None) st.ending = e.player == me_ ? Ending::Defeat : Ending::Victory;
            continue;
        }
        if (e.kind == Event::Pitfall && e.player != me_)
            if (const Entity* t = w.find(e.target); t && t->owner == me_) { alarm(e); say(w, nameOf(w, e.target) + " has fallen into a pit of the other tribe!", kRed, &e.at); }
        if (e.kind == Event::Death && e.type == Type::Hearth && e.player && e.player != me_ && w.visible(me_, tileOf(e.at))) say(w, "The hearth of the neighbours has fallen. As long as they live they can build another.", kOchre, &e.at);
        if (e.player != me_) continue;
        const std::string name = nameOf(w, e.target);
        const auto lifeOf = [&](Id id) { const Entity* p = w.find(id); return p ? p->life : -1; };
        switch (e.kind) {
            case Event::Born: say(w, name + " is born, " + kinOf(w.player(me_), lifeOf(e.target)), kMoss, &e.at); break;
            case Event::Paired: say(w, nameOf(w, e.who) + " and " + name + (e.target && lifeOf(e.target) >= 0 && w.lifeOf(*w.find(e.target)).from >= 0 ? " are a couple now. " + name + " comes to live with us." : " have moved together. They are a couple now."), kMoss, &e.at); break;
            case Event::Grown: say(w, name + " is grown", kMoss, &e.at); break;
            case Event::Aged: say(w, name + " is old now: slower on the way, and too old for children. Nobody tells a story as they do.", kBone, &e.at); break;
            case Event::Fading: say(w, name + " is very old and tired. They will not see another evening after the next. Let them sit by the fire, with their own people near.", kBone, &e.at, true); break;
            case Event::Moved: say(w, name + " has gone to live with " + nameOf(w, e.who) + " at the neighbours' fire. That is not forgotten there.", kOchre, &e.at, true); break;
            case Event::Meeting: {
                const Party p = partyOf(w, me_);
                if (!p.way.empty()) say(w, namesOf(w, p.way) + (p.way.size() == 1 ? " has" : " have") + " set out for " + placeOf(w) + ", back in the evening", kMoss, &e.at);
                if (p.home.empty()) break;
                if (e.value) say(w, namesOf(w, p.home) + (p.home.size() == 1 ? " is" : " are") + " held up, and will follow as soon as they can", kOchre);
                else say(w, "Nobody sets out for " + placeOf(w) + ". The neighbours do not come: they have not forgotten what was done to them.", kOchre, &e.at, true);
                break;
            }
            case Event::SetOut: say(w, nameOf(w, e.who) + " has set out for " + placeOf(w) + " now", kMoss, &e.at); break;
            case Event::CalledOff: if (!answered) say(w, nameOf(w, e.who) + " does not go to the meeting", kOchre, &e.at); break;
            case Event::Parted:
                if (!outcomeOf(w, me_).empty()) st.over = true, st.overBy = w.now() + 60 * kTicksPerSecond;     // told in full, see drawOutcome
                break;
            case Event::Trained: say(w, nameOf(w, e.who) + " has taken up the spear", kOchre, &e.at); break;
            case Event::Downed: alarm(e); say(w, name + (e.value ? " collapses from hunger! Bring food." : e.cause == Cause::Trunk ? " is struck by a falling tree! Hurry." : e.cause == Cause::Rock ? " is struck by a boulder! Hurry." : e.cause == Cause::Fire ? " is burnt! Hurry." : e.cause == Cause::Fall ? " lies broken after a fall! Hurry." : e.cause == Cause::Cold ? " collapses from the cold! Carry them to a fire, nothing else helps." : " has fallen! Hurry."), kRed, &e.at); break;
            case Event::Saved: {
                std::string by;
                if (const int l = lifeOf(e.target); l >= 0)
                    for (const Moment& m : w.player(me_).lives[static_cast<size_t>(l)].story) if (m.kind == Moment::Saved && m.who >= 0) by = kNames[w.player(me_).lives[static_cast<size_t>(m.who)].name];
                say(w, by.empty() ? name + " is saved" : by + " has saved " + name, kMoss, &e.at);
                break;
            }
            case Event::Death:
                if (isHuman(e.type)) {
                    alarm(e);
                    const Player& us = w.player(me_);
                    std::string known;
                    for (const int l : us.fallen) if (us.lives[static_cast<size_t>(l)].name == e.value) known = farewell(us, l);
                    say(w, std::string(kNames[e.value]) + " is dead" + (known.empty() ? "" : ", " + known) + (e.cause == Cause::Age ? ", after a long life" : "") + (us.marching ? ". We pile stones over them." : ". Click them to choose what goes into the grave."), kBone, &e.at, true);
                } else if (isBuilding(e.type) && !isBarrier(e.type)) {     // see Breached
                    alarm(e);
                    say(w, "The " + lower(def(e.type).name) + (e.type == Type::Cave ? " is lost" : e.cause == Cause::Trunk || e.cause == Cause::Rock ? std::string(" is crushed by ") + sim::fate(e.cause) : " is destroyed"), kRed, &e.at);
                }
                break;
            case Event::TakenDown: {
                const std::string back = backAs(e.value, e.flint, e.parts);
                if (e.value) st.gains.push_back({e.at, "+" + std::to_string(e.value), engine::GlWood});
                if (e.type == Type::Campfire) say(w, "The campfire is out" + (back.empty() ? "" : ". What had not burnt is back in the store: " + back), kDim, &e.at);
                else if (!isLine(e.type)) say(w, "The " + lower(def(e.type).name) + (e.who ? " is taken down" : " is given up") + (back.empty() ? "" : ". Back in the store: " + back), kOchre, &e.at);
                else if (fresh(e.kind, static_cast<uint32_t>(e.type), 20)) say(w, "The " + lower(def(e.type).name) + " comes down", kDim, &e.at);
                break;
            }
            case Event::Crushed:
                if (!isBarrier(e.type) && fresh(e.kind, e.target.v, 5)) { alarm(e); say(w, "The " + lower(def(e.type).name) + " is hit by " + sim::fate(e.cause) + ". Somebody should mend it.", kOchre, &e.at); }
                break;
            case Event::Sick: if (fresh(e.kind, e.target.v, 40)) { alarm(e); say(w, name + (w.find(e.target) && w.child(*w.find(e.target)) ? ", a child, has a fever. " + (e.who ? nameOf(w, e.who) + " goes to sit with " + (her(w.find(e.target)->name) ? "her." : "him.") : "Send a grown-up to sit with them.") : " is ill"), kMoss, &e.at); } break;
            case Event::Freezing:
                if (fresh(e.kind, 0, 15) && fresh(e.kind, e.target.v, 60)) { alarm(e); say(w, name + " is freezing", kBlue, &e.at); }
                break;
            case Event::FireOut: if (fresh(e.kind, e.who.v, 20)) { alarm(e); say(w, "A fire has gone out. It needs wood.", kRed, &e.at); } break;
            case Event::FireLit: if (fresh(e.kind, e.who.v, 40)) say(w, "The fire burns again", kOchre, &e.at); break;
            case Event::Hungry: {
                const std::string ate = supper(w);
                say(w, e.value > 1 ? "Hungry again. People are wasting away: bring food!" : "Not enough food. The tribe goes hungry.", kRed);
                if (!ate.empty()) say(w, "All there was: " + ate + ".", kDim);
                break;
            }
            case Event::LowFire: alarm(e); say(w, w.player(me_).parts.bone ? "No wood left. Soon the fire will burn our bones." : "No wood left. The fire is burning down.", kRed, &e.at); break;
            case Event::NoWork:
                if (fresh(e.kind, static_cast<uint32_t>(e.type), 30))
                    say(w, name + " finds no more " + (e.type == Type::Tree ? "trees" : e.type == Type::Snare ? "snares" : wordFor(e.type)) + " nearby", kDim, &e.at);
                break;
            case Event::Deposit:
                if (e.value > 0) st.gains.push_back({e.at, "+" + std::to_string(e.value), glyphOfGoods(e.type)});
                if ((e.type == Type::Carcass || e.type == Type::Shoal) && !w.winter() && w.player(me_).raw > w.mealFor(me_) &&
                    std::none_of(w.entities().begin(), w.entities().end(), [&](const Entity& r) { return r.owner == me_ && r.type == Type::DryingRack; }) && st.first(State::Raw))
                    say(w, "More meat than one evening takes, and raw meat rots. A drying rack makes it last.", kOchre, &e.at, true);
                break;
            case Event::Meal: say(w, "Evening meal for " + std::to_string(w.player(me_).pop) + ": " + supper(w) + ".", kOchre); break;
            case Event::Tale:
                if (e.value < static_cast<int>(w.player(me_).deeds.size())) say(w, nameOf(w, e.who) + " tells: " + told(w.player(me_).deeds[static_cast<size_t>(e.value)]), kOchre, &e.at);
                break;
            case Event::Painted:
                if (e.value < static_cast<int>(w.player(me_).deeds.size())) say(w, nameOf(w, e.who) + " has painted it: " + told(w.player(me_).deeds[static_cast<size_t>(e.value)]) + " (Y to look)", kOchre, &e.at);
                break;
            case Event::Smoke: say(w, "In the clear morning we see smoke to the " + std::string(bearing(home, e.at)) + ". Other people live there. A gift would show that we mean well.", kOchre, nullptr, true); break;
            case Event::Buried: say(w, nameOf(w, e.who) + " has laid " + std::string(kNames[e.value]) + " in the earth", kBone, &e.at); break;
            case Event::Unburied: say(w, "Nobody buried " + std::string(kNames[e.value]) + ". It weighs on everybody.", kRed, &e.at, true); break;
            case Event::Beaded: say(w, nameOf(w, e.who) + " has strung a strand of beads", kOchre, &e.at); break;
            case Event::Gave: say(w, nameOf(w, e.who) + " has given the neighbours " + present(e.type) + ". " + (w.player(3 - me_).friends ? "We are friends." : e.value >= 14 ? "It pleased them." : "They took it."), kMoss, &e.at); break;
            case Event::Given: say(w, nameOf(w, e.who) + " of the other tribe brings us " + present(e.type) + "." + (w.player(me_).owes ? " A gift asks for a gift." : ""), kMoss, &e.at, true); break;
            case Event::Befriended: say(w, e.value ? "The neighbours are our friends now. They will not come as thieves." : "The friendship with the neighbours is over. They may come for our stores again.", e.value ? kMoss : kRed, nullptr, true); break;
            case Event::Slighted: say(w, "The neighbours have waited in vain for a gift in return.", kOchre); break;
            case Event::Asks: say(w, "Our friends are hungry and ask for food.", kOchre, nullptr, true); break;
            case Event::Marrow: say(w, "No plants, no fat: " + std::to_string(e.value) + (e.value == 1 ? " bone was" : " bones were") + " cracked for the marrow.", kDim); break;
            case Event::Lean:
                if (e.value > 1) { alarm(e); say(w, "People fall ill on lean meat alone. They need plants, nuts, fat or marrow.", kRed, nullptr, st.first(State::Lean)); }
                else say(w, "Nothing but lean meat tonight. A second such evening will make people ill.", kOchre);
                break;
            case Event::Snared: if (fresh(e.kind, 0, 60)) say(w, "A hare hangs in the snare", kDim, &e.at); break;
            case Event::Herds: say(w, "The great herds pass to the " + std::string(bearing(home, e.at)) + ", fat from the summer. Hunt now, dry the meat: tomorrow is winter.", kOchre, &e.at, true); break;
            case Event::Built: if (e.type == Type::Cave) say(w, "The cave is ours. Light a fire at its mouth.", kOchre, &e.at); else say(w, e.type == Type::Level ? "The ground is level" : e.type == Type::Ditch ? "The ditch is dug, the bank thrown up" : "The " + lower(def(e.type).name) + " is finished", kOchre, &e.at); break;
            case Event::Pitfall:
                if (e.value) say(w, "A mammoth has put its foot through our pit. The pit is gone, the beast is lame with pain.", kOchre, &e.at);
                else if (isHuman(e.type)) { alarm(e); say(w, "One of the other tribe has fallen into our pit!", kOchre, &e.at); }
                else say(w, "A " + lower(def(e.type).name) + " is down in our pit! Send a spear before it gets out.", kOchre, &e.at);
                break;
            case Event::Escaped: say(w, isHuman(e.type) ? "They have climbed out of our pit" : "The " + lower(def(e.type).name) + " has got out of the pit again", kDim, &e.at); break;
            case Event::Unearthed: st.gains.push_back({e.at, "+" + std::to_string(e.value), engine::GlFood}); if (fresh(e.kind, 0, 3000)) say(w, "The roasting pit is opened: " + std::to_string(e.value) + " food for the evening", kMoss, &e.at); break;
            case Event::Breached: {
                if (!fresh(e.kind, static_cast<uint32_t>(e.type), 8)) break;
                const Entity* who = w.find(e.who);
                alarm(e);
                say(w, who && isAnimal(who->type) ? "A " + lower(def(who->type).name) + " has trodden down our fence" : "They have broken through the " + lower(def(e.type).name) + "!", kRed, &e.at);
                break;
            }
            case Event::Researched:
                say(w, std::string(def(e.tech).name) + " learned", kOchre, &e.at);
                if (e.tech == Tech::ToolAge) {
                    st.toolAge = paused = !scenes;      // else it is shown
                }
                break;
            case Event::Strangers:
                alarm(e);
                speed = 1;
                say(w, "Smoke to the " + std::string(bearing(home, e.at)) + "! " + std::to_string(e.value) + " strangers have made camp.", kRed, &e.at, true);
                break;
            case Event::Spotted:
                if (fresh(e.kind, 0, 30)) { alarm(e); speed = 1; say(w, nameOf(w, e.who) + " shouts: strangers with spears to the " + std::string(bearing(home, e.at)) + "!", kRed, &e.at, true); }
                break;
            case Event::Ambushed: if (fresh(e.kind, 0, 8)) { alarm(e); speed = 1; say(w, name + " is struck from hiding!", kRed, &e.at, true); } break;
            case Event::Broke:
                if (e.value) { if (fresh(e.kind, 1, 6)) say(w, "One of theirs loses heart and runs", kMoss, &e.at); }
                else if (fresh(e.kind, 0, 4)) { alarm(e); say(w, name + " has lost heart and runs!", kRed, &e.at); }
                break;
            case Event::Stalked:
                if (!fresh(e.kind, static_cast<uint32_t>(e.type), 12)) break;
                alarm(e);
                speed = 1;
                if (fresh(e.kind, static_cast<uint32_t>(e.type) | 256, 75)) say(w, e.type == Type::Bear ? "A cave bear rears up at " + name + "! Back away and it lets go, or stand together (G)."
                       : e.type == Type::Lion ? "A cave lion creeps up on " + name + "! Stand together (G)."
                                              : "Wolves circle " + name + ". Do not run: stand together (G).", kRed, &e.at, true);
                break;
            case Event::DrivenOff: if (fresh(e.kind, static_cast<uint32_t>(e.type), 10)) say(w, "The " + lower(def(e.type).name) + (e.type == Type::Wolf ? " pack has" : " has") + " had enough and slinks away", kMoss, &e.at); break;
            case Event::Impaled: say(w, "The " + lower(def(e.type).name) + " has run onto " + nameOf(w, e.who) + "'s spear!", kOchre, &e.at); break;
            case Event::Robbed:
                alarm(e);
                st.robbed = w.now();
                st.robbedAt = flat(e.at);
                speed = 1;                          // time to do something about it
                if (fresh(e.kind, 0, 10)) say(w, "They are plundering our " + lower(def(w.find(e.target) ? w.find(e.target)->type : Type::Hearth).name) + "! Stop the thieves.", kRed, &e.at, true);
                break;
            case Event::Recovered: say(w, "A thief is down. " + std::to_string(e.value) + goods(e.type) + " recovered.", kMoss, &e.at); break;
            case Event::Looted: say(w, "Loot: " + std::to_string(e.value) + goods(e.type) + listed(e.parts) + " brought home", kOchre, &e.at); break;
            case Event::Stolen: say(w, "The raiders got away with " + std::to_string(e.value) + goods(e.type) + listed(e.parts) + ".", kRed, nullptr, true); break;
            case Event::Spoiled: say(w, std::to_string(e.value) + " food has gone bad since yesterday. " + (w.player(me_).raw > 40 ? "Dry or smoke what the evening does not take." : "Berries and cooked meat do not keep."), kOchre); break;
            case Event::Joined: say(w, name + ", a wanderer, has seen our fire and asks to stay.", kMoss, &e.at); break;
            case Event::Kindled: say(w, "The grass is alight. Mind the wind: it blows to the " + std::string(bearing({}, w.wind())) + ".", kOchre, &e.at); break;
            case Event::Lightning: say(w, "Lightning! The dry grass burns to the " + std::string(bearing(home, e.at)) + ".", kRed, &e.at); break;
            case Event::Wildfire: alarm(e); if (fresh(e.kind, 0, 30)) say(w, "The fire is coming close to our camp!", kRed, &e.at); break;
            case Event::Heaved: if (fresh(e.kind, e.target.v, 5)) say(w, "The boulder is loose!", kOchre, &e.at); break;
            case Event::Packed: say(w, "The camp is packed. " + (e.value ? std::to_string(e.value) + " of what we had stays behind." : std::string("Nothing is left behind.")), kOchre); break;
            case Event::Slipped: alarm(e); say(w, name + " slips!", kRed, &e.at); break;
            case Event::Tumbled: if (isHuman(e.type) && fresh(e.kind, e.target.v, 4)) alarm(e); break;
            case Event::StormComing: say(w, "Clouds gather over the heights. Nobody should be up there now.", kBlue); break;
            case Event::ColdEmbers: say(w, "The embers have died. A new fire will take long to drill.", kRed); break;
            case Event::NoFat: if (fresh(e.kind, 0, 60)) say(w, "The last fat is in the lamps. After that it is dark and cold in there.", kRed, &e.at); break;
            case Event::North:
                say(w, upper(landName(e.value)) + ", " + std::to_string(kNorth[e.value].latitude) + "° north. Find a good place and build a hearth: food and wood are on our backs, and the embers will not live long.", kOchre, nullptr, true);
                say(w, "The elders say one could stay to the " + std::string(bearing(middleOf(w, me_), e.at)) + ", where the ring is on the map.", kDim, &e.at);
                break;
            case Event::Endured: if (st.ending == Ending::None) { st.ending = Ending::Endured; paused = true; } break;
            case Event::Arrived: if (st.ending == Ending::None) { st.ending = Ending::Arrived; paused = true; } break;
            case Event::Rockfall: if (w.map().kind == Land::Crossing) { if (fresh(e.kind, 0, 20)) { alarm(e); say(w, "Rocks are coming down!", kRed, &e.at); } } else say(w, "The thaw has loosened the crags. Rocks are coming down to the " + std::string(bearing(home, e.at)) + ".", kRed, &e.at); break;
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
    const Player& own = w.player(me_);
    st.larder = {own.food, own.berries, own.roots, own.nuts, own.dried, own.parts.fat, own.raw};
    st.dream = w.asleep(me_) && w.now() >= st.quiet ? st.dream + 1 : 0;
    if (st.clockKnown && w.night() && !st.night) say(w, w.longNight() ? "A winter night. All lie down to sleep; Stop (S) keeps somebody on watch." : w.dark() ? "Night falls. Stay near the fire." : "It is time to sleep, but the sun stays up.", kBlue);
    if (w.day() % 6 == 3 && w.dayTick() == kDayTicks / 2) {
        const Player& pl = w.player(me_);
        const int meal = pl.pop * kWinterMeal * 2, keeps = pl.dried + pl.nuts + pl.roots + pl.parts.fat;
        say(w, "Winter comes tomorrow. Two days without plants will take " + std::to_string(meal) + " food. What we have that keeps: " + std::to_string(keeps) + ".", keeps < meal ? kRed : kBlue);
    }
    const int burns = w.burns(me_) * 2;
    if (burns && w.day() % 6 == 2 && w.dayTick() == kDayTicks * 3 / 10)
        say(w, "In two days it is winter. Its two nights will burn " + std::to_string(burns) + " wood. We have " + std::to_string(own.wood) + ". What we build now, we cannot burn then.", own.wood < burns ? kOchre : kBlue, nullptr, true);
    if (burns && w.day() % 6 == 3 && w.dayTick() == kDayTicks * 52 / 100)
        say(w, "The fires will burn " + std::to_string(burns) + " wood this winter. We have " + std::to_string(own.wood) + ".", own.wood < burns ? kRed : kBlue, nullptr, true);
    // The sun: what the calendar of the north says, once a year, when it matters.
    const Sun sun = w.sun();
    if (st.clockKnown && w.north() && w.dayTick() == kDayTicks * 27 / 100) {
        const bool up = sun.dawn || sun.dusk;
        if (!up && !st.polar) say(w, "The sun does not rise today, and it will not rise tomorrow. Stay by the fire, stay together.", kBlue, nullptr, true);
        if (up && st.polar) say(w, "The sun! It is back over the hills.", kOchre, nullptr, true);
        if (sun.dawn == 0 && sun.dusk == 1000 && w.day() % 6 == 1) say(w, "The sun does not set these days. It circles, and the herds never sleep.", kOchre);
        st.polar = !up;
    }
    if (st.clockKnown && w.winter() && !st.winter) {
        say(w, "Winter has come. Keep the fires fed.", kBlue);
        if (!w.map().holes.empty()) say(w, "The sea is closed. Where the ice is open seals come up to breathe: right click a hole, and whoever you send waits there.", kBlue, nullptr, true);
    }
    if (st.clockKnown && w.season() != st.season) {
        if (w.season() == Season::Spring) say(w, "The thaw. Fish run up the shallows, cattails sprout. The game is thin and the bushes are bare.", kMoss);
        if (w.season() == Season::Summer) say(w, "Summer. The bushes are full.", kMoss);
        if (w.season() == Season::Autumn) say(w, "Autumn. The hazels are ripe for one day only.", kOchre);
    }
    st.season = w.season();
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
    if (kind != Command::Rally && !c.units.empty()) state_->told = true, state_->inAnger = kind == Command::AttackMove || kind == Command::Kindle;
    commands_.push_back(std::move(c));
}

// As in the best of them: whoever is chosen looks up and asks what it is, whoever is told something says yes, and nobody likes to be prodded.
void Hud::speak(const World& w, float dt) {
    State& st = *state_;
    view_.words.age += dt;
    const bool fresh = !view_.selected.empty() && (st.again || std::any_of(view_.selected.begin(), view_.selected.end(), [&](Id id) { return std::find(st.were.begin(), st.were.end(), id) == st.were.end(); }));
    const bool told = std::exchange(st.told, false), again = std::exchange(st.again, false), angry = std::exchange(st.inAnger, false);
    st.were = view_.selected;
    if (view_.selected.empty() || (!fresh && !told)) return;
    const Entity* who = nullptr;
    const std::vector<Id> people = myPeople(w);
    for (size_t i = 0; i < people.size() && !who; ++i)         // not always the same one, and nobody who lies senseless while others stand
        if (const Entity* e = w.find(people[(i + static_cast<size_t>(st.wordsSaid)) % people.size()]); e && (!e->downed() || people.size() == 1)) who = e;
    if (!who && !told) who = w.find(view_.selected.front());
    if (!who) return;
    if (!told) {
        const bool same = who->id == st.pestered && st.time - st.pesteredAt < 3.5 && view_.selected.size() == 1;
        st.pesters = same ? st.pesters + 1 : 0, st.pestered = who->id, st.pesteredAt = st.time;
    } else st.pesters = 0;
    const bool fedUp = st.pesters >= 4;
    if (view_.words.on() && view_.words.age < 1.2f && (told || again)) return;      // one thing at a time
    const bool human = isHuman(who->type), asleep = who->task == Task::Rest && (w.night() || who->within);
    Say say = told ? (angry || view_.orderHostile ? Say::Fight : Say::Yes) : fedUp ? Say::Enough : Say::Chosen;
    if (human && who->downed()) say = Say::Sore;
    else if (human && !told && !fedUp) say = asleep ? Say::Sleepy : who->hp * 5 < def(who->type).hp * 2 || who->sick > 0 ? Say::Sore : who->warmth < 300 ? Say::Cold : say;
    const int which = fedUp ? st.pesters - 4 : ++st.wordsSaid + static_cast<int>(who->seed % 7);
    view_.words = {who->id.v, say, which, (0.93f + 0.15f * engine::hash01(who->seed * 5u + 9)) * (human && elder(*who, w.child(*who)) ? 0.92f : 1.0f), 0};
    spoke_ = true;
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
    return !e.within && w.explored(me, t) && !(moves && e.owner != me && !w.visible(me, t)) && !w.secret(e, me);
}
// The screen segment that stands for a thing (foot to head) and how near a click must come to it.
struct Outline { vec2 foot, head; float reach; };
Outline outline(const World& w, const Scene& scene, const Camera& cam, const Entity& e) {
    float tall = 0.9f, wide = 0.5f;
    switch (e.type) {
        case Type::Gatherer: case Type::Hunter: tall = 0.95f * kBigness; wide = 0.40f * kBigness; if (e.downed()) tall = 0.3f; break;
        case Type::Tree: tall = e.felled() ? 0.3f : 3.4f; wide = 0.55f; break;
        case Type::Mammoth: tall = 1.6f; wide = 0.9f; break;
        case Type::Bear: case Type::Lion: tall = 0.8f; wide = 0.6f; break;
        case Type::Seal: tall = 0.4f; wide = 0.6f; break;
        case Type::Shoal: tall = 0.1f; wide = 0.7f; break;
        case Type::Boulder: tall = 0.9f; wide = 0.6f; break;
        case Type::TallStone: tall = 3.8f; wide = 0.9f; break;
        case Type::OldTree: tall = 4.4f; wide = 1.5f; break;
        case Type::Spring: tall = 2.6f; wide = 1.5f; break;
        case Type::BerryBush: case Type::Flint: tall = 0.5f; wide = 0.6f; break;
        case Type::Reeds: tall = 0.9f; wide = 0.5f; break;
        case Type::Hazel: tall = 1.1f; wide = 0.6f; break;
        case Type::Carcass: case Type::Grave: tall = 0.4f; break;
        default:
            if (isBuilding(e.type)) {
                wide = static_cast<float>(def(e.type).footprint) * 0.6f;
                tall = e.type == Type::Campfire ? 0.5f : e.type == Type::Cave ? 2.4f : liesLow(e.type) ? 0.2f : e.type == Type::EarthHouse || e.type == Type::Fence ? 0.9f : isBarrier(e.type) ? 1.4f : 1.9f;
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
        st.again = found.size() == 1 && view_.selected == found;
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

// In winter seals breathe where the ice is open. One can point at such a place before there is one to be seen.
const sim::Map::Hole* Hud::holeAt(const World& w, vec2 at) const {
    if (w.winter())
        for (const sim::Map::Hole& h : w.map().holes)
            if (distance(flat(h.shore + (h.sea - h.shore) * sim::Fixed::ratio(6, 10)), at) < 1.9f && w.explored(me_, sim::tileOf(h.shore))) return &h;
    return nullptr;
}

void Hud::rightDown(const World& w, const Scene& scene, const Camera& cam) {
    State& st = *state_;
    if (st.drawing) { st.drawing = false; return; }         // the line first, then the plan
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
        } else if (const sim::Map::Hole* hole = holeAt(w, at); hole && !t) order(Command::Seals, people, flat(hole->shore));
        else order(Command::Move, people, at);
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

Pointing Hud::pointing(const World& w) const {
    if (state_->modal() || state_->at(mouse_)) return Pointing::Plain;
    if (attackMove_) return Pointing::Aim;
    const Entity* e = state_->placing == Type::None ? w.find(view_.hovered) : nullptr;
    if (!e) return view_.overHole && !myPeople(w).empty() ? Pointing::Take : Pointing::Plain;
    if (e->owner == me_) return Pointing::Own;
    if (myPeople(w).empty()) return Pointing::Plain;
    if (e->owner || isAnimal(e->type)) return Pointing::Strike;
    return isResource(e->type) || e->type == Type::Carcass ? Pointing::Take : Pointing::Plain;
}

void Hud::leftDown(const SDL_MouseButtonEvent& b, const World& w, const Scene& scene, Camera& cam) {
    State& st = *state_;
    if (st.help) { st.help = false; paused = st.pauseMenu || st.title; return; }
    if (const Region* r = st.at(mouse_)) {
        if (r->act != Act::Panel && r->act != Act::Button && r->act != Act::Minimap) touch(r->pos, r->size);
        switch (r->act) {
            case Act::Button: if (r->arg < buttons_.size()) press(w, buttons_[r->arg]); break;
            case Act::Person: {
                const Id id{r->arg};
                if (st.shift) std::erase(view_.selected, id);
                else {
                    st.again = view_.selected.size() == 1 && view_.selected.front() == id;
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
            case Act::Party:                        // the mark at the top: who goes, or how they are getting on
                if (!w.meeting().on) { askWhoGoes(w); break; }
                cam.target = flat(w.meeting().at);
                view_.selected = {w.meeting().mark};
                break;
            case Act::CancelJob: order(Command::CancelJob, {Id{r->arg}}); break;
            case Act::Resume: st.pauseMenu = paused = false; break;
            case Act::Quit: quit = true; break;
            case Act::Continue:
                if (st.wall) {
                    st.wall = false;
                    paused = st.modal();
                    break;
                }
                if (st.toolAge) st.toolAge = false;
                else if (st.elders) st.elders = false;
                else if (st.talk != State::Talk::None) st.talk = State::Talk::None;
                else st.endingDismissed = true;
                paused = false;
                break;
            case Act::Save: wish_ = Wish::Save; st.pauseMenu = paused = false; break;
            case Act::Load: wish_ = Wish::Load; break;
            case Act::Newest: wish_ = Wish::Continue; break;
            case Act::Sound: sound = !sound; break;
            case Act::Scenes: scenes = !scenes; break;
            case Act::Winters: gentle = !gentle; break;
            case Act::Wheel: wheel = wheel == Wheel::Guess ? Wheel::Slide : wheel == Wheel::Slide ? Wheel::Zoom : Wheel::Guess; break;
            case Act::NewValley:
                if (st.title && gentle == w.gentle()) st.title = paused = false;     // it is already waiting behind the title
                else wish_ = Wish::NewValley;
                break;
            case Act::Crossing: wish_ = Wish::Crossing; break;
            case Act::Again: wish_ = Wish::Again; break;
            case Act::Morning: wish_ = Wish::Morning; morning = r->arg; break;
            case Act::Wall: showWall(); break;
            case Act::Kin: showKin(); break;
            case Act::Elders: st.pauseMenu = false; showElders(); break;
            case Act::Life: showKin(static_cast<int>(r->arg)); break;
            case Act::Goer: {
                const Id id{r->arg};
                if (const auto it = std::find(st.goers.begin(), st.goers.end(), id); it != st.goers.end()) st.goers.erase(it);
                else st.goers.push_back(id);
                break;
            }
            case Act::ToMeet:
            case Act::Wed: {
                const Meeting& m = w.meeting();
                Command c{.kind = r->act == Act::Wed ? Command::Wed : Command::Meet, .player = static_cast<uint8_t>(me_)};
                if (const Id mover = r->arg == 1 ? m.two : m.one; r->act == Act::Wed && r->arg) {
                    if (const Deny why = w.canWed(mover); why != Deny::None) { say(w, whyNotWed(w, mover, me_), kRed), touch(r->pos, r->size, true); break; }
                    c.units = {mover};
                }
                if (r->act == Act::ToMeet) {        // 1: nobody
                    if (r->arg) st.goers.clear();
                    settleWhoGoes(w);
                    break;
                }
                commands_.push_back(std::move(c));
                st.talk = State::Talk::None;
                paused = false;
                break;
            }
            case Act::Panel: break;
        }
        return;
    }
    if (st.modal()) return;
    if (st.placing != Type::None) {
        const vec2 at = site(w, groundAt(w, scene, cam, mouse_));
        if (isDrawn(st.placing) && !st.drawing) st.drawing = st.held = true, st.drawnFrom = at;       // drag, or click again at the other end
        else lay(w, at);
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

void Hud::lay(const World& w, vec2 at) {
    State& st = *state_;
    std::vector<Id> builders;
    for (Id id : myPeople(w))
        if (w.find(id)->type == Type::Gatherer || w.player(me_).marching) builders.push_back(id);
    const Type type = st.placing;
    const vec2 from = st.drawing ? st.drawnFrom : at;
    const Player& pl = w.player(me_);
    const Cost cost = st.carried.v ? Cost{} : w.costOf(me_, type);
    st.drawing = false;
    if (!pl.canPay(cost)) say(w, reason(Deny::Cost, pl, cost), kRed);
    else if (isDrawn(type) ? w.plan(me_, type, exact(from), exact(at)).empty() : !w.canPlace(me_, type, World::cornerFor(type, exact(at)))) {
        say(w, type == Type::Level ? "It is level enough there, or it is rock." : reason(type == Type::Snare && !w.haresCome(center(World::cornerFor(type, exact(at)))) ? Deny::Scared : Deny::Place, pl, cost), kRed);
    } else if (!isDrawn(type) && w.shutsIn(me_, type, World::cornerFor(type, exact(at)))) say(w, reason(Deny::Shut, pl, cost), kRed);
    else if (st.carried.v) {
        order(Command::Shift, std::move(builders), at, st.carried);
        st.placing = Type::None;
    } else if (!builders.empty()) {
        order(Command::Build, builders, from);
        commands_.back().type = type;
        commands_.back().to = exact(at);
        st.knowsBuild = true;
        if (!st.shift) st.placing = Type::None;
        else if (isLine(type)) st.drawing = true, st.drawnFrom = flat(center(World::layout(type, exact(from), exact(at)).back()));      // the next stretch goes on from here
    }
}

// What it would look like. More than there is wood for is not drawn.
Ghost Hud::ghost(const World& w, vec2 at) const {
    const State& st = *state_;
    const Player& pl = w.player(me_);
    const Cost one = st.carried.v ? Cost{} : w.costOf(me_, st.placing);
    Ghost g;
    g.type = st.placing;
    g.corner = World::cornerFor(st.placing, exact(at));
    g.allowed = w.canPlace(me_, st.placing, g.corner) && pl.canPay(one) && !w.shutsIn(me_, st.placing, g.corner);
    if (!isDrawn(st.placing) && st.placing != Type::Gate) return g;
    const sim::Vec2 from = exact(st.drawing ? st.drawnFrom : at), to = exact(at);
    g.tiles = World::layout(st.placing, from, to);
    const std::vector<Tile> good = st.placing == Type::Gate ? g.allowed ? g.tiles : std::vector<Tile>{} : w.plan(me_, st.placing, from, to);
    Cost sum;
    for (const Tile t : g.tiles) {
        bool fits = std::find(good.begin(), good.end(), t) != good.end();
        if (fits) {
            sum.food += one.food, sum.wood += one.wood, sum.stone += one.stone;     // nothing that is drawn takes hides or bones
            fits = pl.canPay(sum);
        }
        g.fits.push_back(fits);
        const sim::Vec2 bank = st.placing == Type::Ditch ? w.bankSide(me_, center(t), to - from) : sim::Vec2{};
        g.bank.push_back({bank.x.floor(), bank.y.floor()});
    }
    g.allowed = std::find(g.fits.begin(), g.fits.end(), true) != g.fits.end();
    return g;
}

// Whoever was chosen before, or else all for whom somebody might be there.
void Hud::askWhoGoes(const World& w) {
    State& st = *state_;
    const Meeting& m = w.meeting();
    const int next = w.nextMeeting();
    const bool settled = m.said[me_] && m.said[me_] == (m.on ? w.day() : next);
    const std::vector<Id> all = w.unmarried(me_);
    st.goers.clear();
    const Party p = partyOf(w, me_);
    const auto goes = [&](Id id) { for (const auto* some : {&p.home, &p.way, &p.there}) if (std::find(some->begin(), some->end(), id) != some->end()) return true; return false; };
    for (const Id id : all)
        if (settled ? goes(id) : !w.player(me_).met || w.suits(*w.find(id))) st.goers.push_back(id);
    st.invited = false;
    st.talk = State::Talk::Invited;
    st.focus = st.goers.empty() ? 0 : all.size();       // on the first button after the faces
    paused = true;
}

void Hud::settleWhoGoes(const World& w) {
    State& st = *state_;
    Command c{.kind = Command::Meet, .player = static_cast<uint8_t>(me_)};
    c.units = st.goers;
    if (st.goers.empty()) c.type = Type::Hearth;
    const std::string who = namesOf(w, st.goers), when = w.meeting().on ? st.goers.size() == 1 ? " sets out" : " set out" : w.soonMeeting() == w.day() ? " will set out this morning" : " will set out tomorrow morning";
    say(w, st.goers.empty() ? "Nobody goes to the meeting this time" : who + when + " for " + placeOf(w) + ", all by themselves. There is nothing more to do.", st.goers.empty() ? kDim : kMoss, st.goers.empty() ? nullptr : &w.meeting().at);
    commands_.push_back(std::move(c));
    st.talk = State::Talk::None;
    paused = false;
    tap_ = Tap::Light;
}

void Hud::press(const World& w, const Button& b) {
    State& st = *state_;
    touch(b.pos, b.size, b.state != Deny::None);
    if (b.state != Deny::None) {
        say(w, reason(b.state, w.player(me_), b.cost), kRed);
        return;
    }
    if (b.wall) { showWall(); return; }
    if (b.kin) { showKin(); return; }
    if (b.goers) { askWhoGoes(w); return; }
    if (b.place != Type::None) {
        st.putAway();
        st.placing = b.place;
        st.carried = b.command.kind == Command::Shift ? b.command.target : Id{};
    } else if (b.opens != Button::Opens::Nothing) {
        st.buildMenu = b.opens == Button::Opens::Plans;
        st.digMenu = b.opens == Button::Opens::Digging;
        st.wayMenu = b.opens == Button::Opens::Way;
    } else if (b.command.kind == Command::AttackMove || b.command.kind == Command::Kindle) {
        attackMove_ = true;
        torch_ = b.command.kind == Command::Kindle;
        st.putAway();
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
            const bool stays = st.choices[st.focus].act == Act::Goer;      // one after the other
            leftDown({}, w, scene, cam);
            if (!stays) st.focus = 0;
        }
        return;
    }
    if (c == SDLK_F11) {
        SDL_Event e{};
        e.key = k;
        if (SDL_Window* win = SDL_GetWindowFromEvent(&e)) SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
        return;
    }
    if (c == SDLK_M) { sound = !sound; reply(w, sound ? "Sound on" : "Sound off"); return; }
    if (c == SDLK_F9 && !st.title) { wish_ = Wish::Load; return; }
    if (st.wall && (c == SDLK_ESCAPE || c == (st.kin ? SDLK_U : SDLK_Y))) { st.wall = false; paused = st.modal(); return; }
    if (c == SDLK_Y && !st.title && !st.elders && st.talk == State::Talk::None) { showWall(); return; }
    if (c == SDLK_U && !st.title && !st.elders && st.talk == State::Talk::None) {
        layoutButtons(w);                           // for some of what can be chosen U is an order already
        if (st.modal() || std::none_of(buttons_.begin(), buttons_.end(), [](const Button& b) { return b.hotkey == SDLK_U; })) {
            const Entity* who = view_.selected.size() == 1 ? w.find(view_.selected[0]) : nullptr;
            showKin(who && who->owner == me_ ? who->life : -1);
            return;
        }
    }
    if (st.wall) return;
    if (st.talk == State::Talk::Invited && c == SDLK_ESCAPE) { settleWhoGoes(w); return; }
    if (st.talk != State::Talk::None && c == SDLK_ESCAPE) { st.talk = State::Talk::None; paused = false; tap_ = Tap::Light; return; }       // the two who ask will do as they think right
    if (st.title || st.elders || st.talk != State::Talk::None || st.toolAge || (st.ending != Ending::None && !st.endingDismissed)) return;
    if (c == SDLK_ESCAPE || c == SDLK_F10) {        // in full screen some browsers keep Escape for themselves
        if (st.pauseMenu) st.pauseMenu = paused = false;
        else if (st.drawing) st.drawing = false;
        else if (st.placing != Type::None || attackMove_) { st.placing = Type::None; attackMove_ = false; }
        else if (st.buildMenu || st.digMenu || st.wayMenu) st.putAway();
        else if (!view_.selected.empty()) view_.selected.clear();
        else st.pauseMenu = paused = true;
        return;
    }
    if (c == SDLK_F5) { wish_ = Wish::Save; return; }
    if (c == SDLK_P || c == SDLK_PAUSE) {
        paused = !paused;
        st.pauseMenu &= paused;
        tap_ = Tap::Light;
        return;
    }
    if (st.pauseMenu) return;
    if (c == SDLK_EQUALS || c == SDLK_PLUS || c == SDLK_KP_PLUS) { speed = std::min(speed * 2, 4); reply(w, speed == 4 ? "Four times as fast. It goes no faster." : "Twice as fast"); return; }
    if (c == SDLK_MINUS || c == SDLK_KP_MINUS) { speed = std::max(speed / 2, 1); reply(w, speed == 1 ? "At its own pace" : "Twice as fast"); return; }
    if (c >= SDLK_0 && c <= SDLK_9) {
        const int n = static_cast<int>(c - SDLK_0);
        if (k.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) {
            groups_[n] = view_.selected;
            reply(w, "Group " + std::to_string(n) + (view_.selected.empty() ? " is empty now" : ": " + std::to_string(view_.selected.size()) + (view_.selected.size() == 1 ? " is" : " are") + " in it"));
            return;
        }
        std::erase_if(groups_[n], [&](Id id) { return !w.find(id); });
        if (groups_[n].empty()) { reply(w, "Nobody is in group " + std::to_string(n) + ". Ctrl or Cmd with the number puts there whoever is chosen."); return; }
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
        else reply(w, "Nothing has happened yet");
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
        if (idle.empty()) { reply(w, c == SDLK_PERIOD ? "Nobody is idle" : "No hunter is idle"); return; }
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
    constexpr Type kinds[] = {Type::BerryBush, Type::Reeds, Type::Hazel, Type::Snare, Type::TrapPit, Type::Tree, Type::Flint, Type::Shoal, Type::Carcass, Type::Deer, Type::Seal, Type::Cave, Type::Mammoth, Type::Boulder, Type::TallStone, Type::OldTree, Type::Spring};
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
    if (!st.keys || st.drawing) return at;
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
        case SDLK_LEFTBRACKET: case SDLK_PAGEDOWN: cam.height = std::min(cam.height * 1.15f, Camera::kFar); break;
        case SDLK_RIGHTBRACKET: case SDLK_PAGEUP: cam.height = std::max(cam.height / 1.15f, Camera::kNear); break;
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
        case SDL_EVENT_QUIT: quit |= !engine::kBrowser; break;      // there it comes before the player has said yes
        case SDL_EVENT_WINDOW_MOUSE_LEAVE: st.mouseInside = false; break;     // it is inside again once it moves: before that nobody knows where
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            std::fill(std::begin(st.arrows), std::end(st.arrows), false);
            st.shift = st.panning = st.mapDrag = dragging_ = st.drawing = false;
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
            if (e.button.button == SDL_BUTTON_MIDDLE) st.panning = !st.modal();
            else if (e.button.button == SDL_BUTTON_RIGHT || (e.button.button == SDL_BUTTON_LEFT && engine::ctrlClicks())) {
                if (!st.modal()) rightDown(w, scene, cam);
            } else if (e.button.button == SDL_BUTTON_LEFT) leftDown(e.button, w, scene, cam);
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            mouse_ = pixels(e.button.x, e.button.y);
            if (e.button.button == SDL_BUTTON_MIDDLE) st.panning = false;
            if (e.button.button != SDL_BUTTON_LEFT) break;
            st.mapDrag = false;
            if (st.drawing && std::exchange(st.held, false) && !st.at(mouse_)) {        // let go at the other end; where it began, it is only a click
                if (const vec2 at = groundAt(w, scene, cam, mouse_); tileOf(exact(at)) != tileOf(exact(st.drawnFrom))) lay(w, at);
            }
            if (dragging_) {
                dragging_ = false;
                leftUp(w, scene, cam);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            if (st.modal()) break;
            // Two fingers on a touchpad slide the land, as in every map; a wheel zooms. With Cmd, Ctrl or Alt held
            // the fingers zoom, and so does a pinch. Where the guess is wrong, the menu has the last word.
            if (engine::fingers(e.wheel)) st.fingersAt = e.wheel.timestamp;
            const bool slide = wheel == Wheel::Slide || (wheel == Wheel::Guess && (e.wheel.x != 0 || (st.fingersAt && e.wheel.timestamp - st.fingersAt < 1'500'000'000)));
            if (slide && !engine::zoomHeld()) {
                const vec2 d = glm::clamp(vec2(e.wheel.x, -e.wheel.y) * engine::kSlide, -engine::kSlideMost, engine::kSlideMost) * cam.height;
                cam.target += d.x * vec2(0.7071f, -0.7071f) + d.y * 2.0f * vec2(0.7071f);
                break;
            }
            const vec2 before = groundAt(w, scene, cam, mouse_);
            cam.height = std::clamp(cam.height * std::pow(0.88f, e.wheel.y), Camera::kNear, Camera::kFar);
            cam.target += before - groundAt(w, scene, cam, mouse_);
            break;
        }
        case SDL_EVENT_PINCH_UPDATE:
            if (!st.modal() && e.pinch.scale > 0.01f) cam.height = std::clamp(cam.height / e.pinch.scale, Camera::kNear, Camera::kFar);
            break;
        default: break;
    }
}

void Hud::update(const World& w, const Scene& scene, Camera& cam, float dt) {
    State& st = *state_;
    st.time += dt;
    view_.orderAge += dt;
    for (Message& m : messages_) m.age += dt;
    for (State::Gain& g : st.gains) g.age += dt;
    std::erase_if(st.gains, [](const State::Gain& g) { return g.age > 1.8f; });
    for (State::Touch& t : st.touches) t.age += dt;
    std::erase_if(st.touches, [](const State::Touch& t) { return t.age > 0.4f; });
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
    speak(w, dt);
    st.explainFor -= dt;
    if (st.keys == SDL_CursorVisible()) st.keys ? SDL_HideCursor() : SDL_ShowCursor();
    if (st.keys && !st.modal()) mouse_ = aim(w, scene, cam);
    view_.hovered = st.at(mouse_) || st.modal() || !(st.mouseInside || st.keys) ? Id{} : pick(w, scene, cam, mouse_);
    view_.overHole = !w.map().holes.empty() && !st.at(mouse_) && !st.modal() && holeAt(w, groundAt(w, scene, cam, mouse_));
    const Entity* only = view_.selected.size() == 1 ? w.find(view_.selected[0]) : nullptr;
    const bool way = st.wayMenu && only && only->type == Type::Hearth && only->owner == me_;       // the only list that belongs to a fire and not to people
    const bool carrying = st.placing != Type::None && st.carried.v && only && only->id == st.carried;      // a fire is moved by whoever is near, nobody has to be chosen for it
    if (myPeople(w).empty() && !carrying) {
        attackMove_ = false;
        st.putAway();
    }
    st.wayMenu = way;
    view_.ghost = {};
    if (st.placing != Type::None && !st.at(mouse_)) view_.ghost = ghost(w, site(w, groundAt(w, scene, cam, mouse_)));
}

// --- the command grid -------------------------------------------------------------------------

void Hud::layoutButtons(const World& w) {
    State& st = *state_;
    buttons_.clear();
    const Player& pl = w.player(me_);
    auto add = [&](int slot, int glyph, std::string title, std::string body, SDL_Keycode hotkey) -> Button& {
        const float cell = 74 * st.s, gap = 6 * st.s;
        Button b;
        b.pos = vec2(st.screen.x - (kMap + kCard - 8) * st.s, st.screen.y - kBar * st.s) +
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
            if (const Entity* e = w.find(id); e->type == Type::Gatherer || pl.marching) {
                gatherers.push_back(id);
                grown |= !w.child(*e);
            }
        if ((st.buildMenu || st.digMenu) && !gatherers.empty()) {
            struct Plan { Type type; SDL_Keycode key; };
            constexpr Plan plans[] = {{Type::Hut, SDLK_H},       {Type::DryingRack, SDLK_D}, {Type::Stockpile, SDLK_S},
                                      {Type::Campfire, SDLK_C},  {Type::Lodge, SDLK_L},      {Type::Hearth, SDLK_E},
                                      {Type::HideFrame, SDLK_T}, {Type::Workshop, SDLK_K},   {Type::Smokehouse, SDLK_O},
                                      {Type::BoneHouse, SDLK_B}, {Type::SpiritPole, SDLK_R}};
            constexpr Plan works[] = {{Type::StoragePit, SDLK_S}, {Type::TrapPit, SDLK_T}, {Type::RoastPit, SDLK_R}, {Type::EarthHouse, SDLK_E}, {Type::Level, SDLK_L},
                                      {Type::Fence, SDLK_F},      {Type::Palisade, SDLK_W}, {Type::Gate, SDLK_G},      {Type::Ditch, SDLK_D}};
            int slot = 0;
            for (const Plan& plan : st.digMenu ? std::span<const Plan>(works) : std::span<const Plan>(plans)) {
                if (pl.marching && plan.type != Type::Campfire && plan.type != Type::Hearth) continue;
                const Def& d = def(plan.type);
                Button& b = add(slot++, glyphOf(w, Entity{.type = plan.type}), d.name, d.blurb, plan.key);
                b.cost = w.costOf(me_, plan.type);
                b.place = plan.type;
                b.state = !grown ? Deny::People : w.needs(plan.type) != Tech::Count && !pl.has(w.needs(plan.type)) ? Deny::Know : pl.canPay(b.cost) ? Deny::None : Deny::Cost;
            }
            add(11, engine::GlCancel, "Back", "Put the plans away.", SDLK_ESCAPE).opens = Button::Opens::Back;
            return;
        }
        int slot = 0;
        if (!gatherers.empty()) add(slot++, engine::GlHut, "Build", pl.marching ? "Light a campfire for the night, or settle down here with a new hearth." : "Raise a shelter, a store or a fire.", SDLK_B).opens = Button::Opens::Plans;
        if (!gatherers.empty() && !pl.marching) {
            add(slot++, engine::GlDig, "Dig and fence", "Pits to keep meat cold or to catch what runs, houses sunk into the earth, fences, palisades, ditches, level ground.", SDLK_D).opens = Button::Opens::Digging;
            Button& b = add(slot++, engine::GlSnare, "Set a snare", def(Type::Snare).blurb, SDLK_V);
            b.cost = def(Type::Snare).cost;
            b.place = Type::Snare;
            b.state = !grown ? Deny::People : pl.canPay(b.cost) ? Deny::None : Deny::Cost;
        }
        Button& a = add(slot++, engine::GlAttack, "Attack-move", "March and fight whatever threatens. At the other tribe's camp, hunters fill their arms from the stores and run home.", SDLK_A);
        a.command.kind = Command::AttackMove;
        Button& f = add(slot++, engine::GlFire, "Set fire", "Light the dry grass. The wind carries it, beasts run before it, and it spares nobody. Snow, water and worn earth stop it.", SDLK_F);
        f.command.kind = Command::Kindle;
        f.state = w.winter() ? Deny::Damp : Deny::None;
        Button& g = add(slot++, engine::GlShield, "Stand together", "Close ranks, back to back, spears planted. Wolves and lions think twice, and a charging beast runs onto the points. They stay until told otherwise.", SDLK_G);
        g.command.kind = Command::Hold;
        g.command.units = people;
        Button& s = add(slot++, engine::GlStop, "Stop", "Drop what you are doing.", SDLK_S);
        s.command.kind = Command::Stop;
        s.command.units = people;
        Button& r = add(slot++, engine::GlRest, "Rest", "Go into a hut or lie down by a fire until healed. At night they sleep till morning. Right click a hut to choose which one.", SDLK_R);
        r.command.kind = Command::Rest;
        r.command.units = people;
        return;
    }
    if (view_.selected.size() != 1) return;
    const Entity* e = w.find(view_.selected[0]);
    if (e && e->owner == me_ && e->type == Type::Grave && e->unburied()) {
        auto with = [&](int at, Type what, int glyph, const char* title, const char* body, SDL_Keycode hotkey) {
            Button& b = add(at, glyph, title, body, hotkey);
            if (what == Type::Hunter) b.cost = kGraveSpear;
            b.command.kind = Command::Lay;
            b.command.units = {e->id};
            b.command.type = what;
            b.state = w.canLay(me_, *e, what);
        };
        with(0, Type::None, engine::GlBeads, "Beads into the grave", "A strand of beads goes into the ground with them. Grief passes sooner, and whoever stands by the grave is braver for a day: here nobody is forgotten.", SDLK_Z);
        with(1, Type::Hunter, engine::GlHunter, "A spear into the grave", "A good spear goes into the ground with them. Grief passes sooner, and whoever stands by the grave is braver for a day.", SDLK_U);
        return;
    }
    if (e && isLandmark(e->type)) {
        const int next = w.nextMeeting();
        Button& b = add(0, engine::GlDance, "Who goes", "Choose who goes to the next meeting. They set out by themselves in the morning and are back in the evening.", SDLK_G);
        b.goers = true;
        b.state = !w.meeting().on && (!next || next > w.day() + 1) ? Deny::Early : w.unmarried(me_).empty() ? Deny::Nobody : Deny::None;
        return;
    }
    if (e && e->owner == me_ && isBuilding(e->type) && e->type != Type::Cave && !(e->type == Type::Hearth && !e->undone && w.canTakeDown(*e) == Deny::Last)) {
        const bool fire = e->type == Type::Campfire, line = isLine(e->type);
        const Cost good = w.salvage(*e);
        const std::string back = backAs(good.wood, good.stone, good.parts);
        const auto down = [&](int at, const char* title, const std::string& body, SDL_Keycode hotkey, Type whole) {
            Button& b = add(at, engine::GlCancel, title, body, hotkey);
            b.command.kind = Command::TakeDown;
            b.command.target = e->id;
            b.command.type = whole;
            b.state = e->undone ? Deny::None : w.canTakeDown(*e);
        };
        const std::string comes = back.empty() ? " Nothing of it is worth keeping." : " Comes back: " + back + ".";
        if (e->undone) down(11, "Let it stand", "Thought better of it. What is left of it stays; if something is missing already, somebody has to put it right.", SDLK_D, line ? e->type : Type::None);
        else if (fire && e->built()) down(11, "Put it out", "Whoever is nearest pulls the fire apart and takes the good wood home. A fire that nobody needs only eats." + comes, SDLK_D, Type::None);
        else if (e->progress <= 0) down(11, "Give it up", "Nobody has begun here yet: all that was meant for it is free again." + comes, SDLK_D, line ? e->type : Type::None);
        else {
            down(11, line ? "Take this piece out" : "Take it down", "Whoever is nearest takes it apart, three times as fast as it was built. Hides, bones and flint are as good as before, a third of the wood is not." + comes, SDLK_D, Type::None);
            if (line) down(10, "Take the whole line down", "All that stands in one row with it, piece by piece.", SDLK_L, e->type);
        }
    }
    if (!e || e->owner != me_ || !isBuilding(e->type) || !e->built() || e->undone) return;
    if (st.wayMenu && e->type == Type::Hearth) {
        auto go = [&](int at, int glyph, const char* title, const char* body, SDL_Keycode hotkey, Type most) {
            Button& b = add(at, glyph, title, body, hotkey);
            b.command.kind = Command::North;
            b.command.units = {e->id};
            b.command.type = most;
            b.state = w.canGo(me_);
            b.cost = w.firstFire(me_);
        };
        const std::string all = " Everybody comes along, and everything we have learned. The camp stays behind, with the graves and the children not yet born.";
        go(0, engine::GlFood, "Go, food first", ("Full packs, mostly food. There will be little to burn on the first evenings." + all).c_str(), SDLK_Q, Type::BerryBush);
        go(1, engine::GlWood, "Go, wood first", ("Full packs, mostly firewood. It is worth more with every step north, but it does not fill a stomach." + all).c_str(), SDLK_W, Type::Tree);
        add(11, engine::GlCancel, "Stay", "This is a good place.", SDLK_ESCAPE).opens = Button::Opens::Back;
        return;
    }
    int slot = 0;
    auto train = [&](Type unit, int glyph, const char* title, const char* body, SDL_Keycode hotkey) {
        Button& b = add(slot++, glyph, title, body, hotkey);
        b.cost = def(unit).cost;
        b.state = w.canQueue(me_, *e, unit, Tech::Count);
        b.command.kind = Command::Train;
        b.command.units = {e->id};
        b.command.type = unit;
    };
    if (e->type == Type::Hearth) {
        train(Type::Gatherer, engine::GlChild, "Raise a child", "A new life for the tribe. Children gather plants and look after snares until they are grown.", SDLK_C);
        if (const int mother = w.motherToBe(me_, static_cast<int>(e->queue.size())); mother >= 0)
            buttons_.back().body += std::string(" It would be a child of ") + kNames[pl.lives[static_cast<size_t>(mother)].name] + " and " + kNames[pl.lives[static_cast<size_t>(pl.lives[static_cast<size_t>(mother)].mate)].name] + ".";
    }
    if (e->type == Type::Hearth) {
        const bool called = pl.called == w.day();
        Button& b = add(slot++, engine::GlDance, called ? "Let them work" : "Call to the fire", "This evening all come, eat and listen to stories. It costs the last light of the day. Whoever has heard a tale is braver until the next evening, children learn from it, and grief grows lighter. In autumn and winter they come by themselves.", SDLK_J);
        b.command.kind = Command::Call;
        b.command.units = {e->id};
        b.state = w.longNight() && w.dayTick() > kDayTicks / 2 ? Deny::Busy : w.dayTick() > kMealtime ? Deny::Late : Deny::None;
    }
    if (e->type == Type::Cave || e->type == Type::SpiritPole) {
        Button& b = add(slot++, engine::GlHand, "Paint what happened", "Somebody mixes ochre with fat and paints the greatest deed that is not on the wall yet. What is only told is forgotten in time; what is painted stays, and makes the tribe braver for good.", SDLK_R);
        b.cost = {0, 0, 0, {.fat = 5}};
        b.command.kind = Command::Paint;
        b.command.units = {e->id};
        b.state = w.nextDeed(me_, true) < 0 ? Deny::Untold : pl.canPay(b.cost) ? Deny::None : Deny::Cost;
    }
    if (e->type == Type::Hearth || e->type == Type::Cave || e->type == Type::SpiritPole) {
        Button& b = add(slot++, engine::GlSpiral, "What we remember", "Everything the tribe has painted, and what it still knows by heart.", SDLK_Y);
        b.wall = true;
    }
    if (e->type == Type::Hearth && w.map().kind == Land::Valley && w.player(3 - me_).alive) {
        auto gift = [&](Gift g, int glyph, const char* title, const char* body, SDL_Keycode hotkey) {
            Button& b = add(slot++, glyph, title, body, hotkey);
            b.cost = giftCost(g);
            b.command.kind = Command::Give;
            b.command.units = {e->id};
            b.command.type = signOf(g);
            b.state = w.canGive(me_, g);
        };
        std::string how = std::string(" ") + mood(w, me_);
        for (const Entity& p : w.entities()) if (p.owner == me_ && isHuman(p.type) && p.task == Task::Visit) how += " " + nameOf(w, p.id) + " is on the way with a gift just now.";
        gift(Gift::Beads, engine::GlBeads, "Give beads", ("Somebody walks over to the neighbours with a strand of beads. Nothing pleases them more. Friends do not raid, and they feed us when we starve. Friendship fades without new gifts, and they give something back." + how).c_str(), SDLK_Z);
        gift(Gift::Furs, engine::GlFur, "Give furs", ("Somebody carries furs over to the neighbours. A good gift." + how).c_str(), SDLK_U);
        gift(Gift::Food, engine::GlFood, "Give food", ("Somebody carries food over to the neighbours. A small thing when they have enough, never forgotten when they are hungry." + how).c_str(), SDLK_I);
    }
    if (e->type == Type::Campfire && e->built()) {
        Button& b = add(slot++, engine::GlCampfire, "Move the fire", "Choose a place. Whoever is nearest lays the fire there, and when it burns, this one is taken up. It costs nothing but the way. A fire warms those who work beside it, and it eats the same wherever it burns.", SDLK_C);
        b.place = Type::Campfire;
        b.command.kind = Command::Shift;
        b.command.target = e->id;
    }
    if (e->type == Type::Workshop) {
        Button& b = add(slot++, engine::GlBeads, "String beads", "Somebody sits down by the fire, pierces bone and shells and strings a strand of beads. In winter, when little else calls, it goes faster. Strands we keep are worn; as a gift nothing pleases the neighbours more.", SDLK_Z);
        b.cost = kBeadCost;
        b.command.kind = Command::Beads;
        b.command.units = {e->id};
        b.state = pl.canPay(b.cost) ? Deny::None : Deny::Cost;
    }
    if (e->type == Type::Hearth && w.map().kind == Land::Crossing) {
        auto pack = [&](int glyph, const char* title, const char* body, SDL_Keycode hotkey, Type most) {
            Button& b = add(slot++, glyph, title, body, hotkey);
            b.command.kind = Command::Pack;
            b.command.units = {e->id};
            b.command.type = most;
        };
        pack(engine::GlFood, "Pack up, food first", "Break camp and march. Full packs, mostly food: enough for the evenings, little to burn. Heavy loads tire people.", SDLK_Q, Type::BerryBush);
        pack(engine::GlWood, "Pack up, wood first", "Break camp and march. Full packs, mostly firewood: warm nights, hungry evenings. Heavy loads tire people.", SDLK_W, Type::Tree);
        pack(engine::GlBoot, "Pack up, travel light", "Break camp and march with half-empty packs. Quick and less tiring, but nothing may go wrong.", SDLK_E, Type::None);
    }
    if (e->type == Type::Hearth && w.map().kind == Land::Valley && w.north() < kFarthest) {
        Button& b = add(slot++, engine::GlNorth, "Further north", ("After a winter lived through here, the tribe can go on to " + landName(w.north() + 1) + ". Look at the way first: this only opens it.").c_str(), SDLK_W);
        b.opens = Button::Opens::Way;       // to look costs nothing
    }
    if (pl.has(Tech::Lamps) && (e->type == Type::Hearth || isRoof(e->type))) {
        Button& b = add(slot++, engine::GlLamp, pl.saveFat ? "Burn the fat" : "Keep the fat", pl.saveFat ? "The lamps are cold, and all the fat is for eating. Light them again: a piece of fat keeps a roof warm for half a minute."
                                                                                                  : "The lamps burn wherever people are under a roof in the cold and no fire is near, and the hearth burns fat when the wood is gone. Put them out and keep the fat for eating.", SDLK_L);
        b.command.kind = Command::Lamps;
    }
    if (e->type == Type::Lodge)
        train(Type::Hunter, engine::GlHunter, "Teach a hunter", "A grown gatherer takes up the spear. Nobody new is born of it.", SDLK_T);
    constexpr SDL_Keycode techKey[] = {SDLK_X, SDLK_K, SDLK_O, SDLK_F, SDLK_L, SDLK_T, SDLK_G, SDLK_B, SDLK_S, SDLK_X, SDLK_H, SDLK_U, SDLK_I, SDLK_G, SDLK_O, SDLK_W, SDLK_L};     // not P or M: those are taken
    static_assert(std::size(techKey) == static_cast<size_t>(Tech::Count));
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

}  // namespace game
