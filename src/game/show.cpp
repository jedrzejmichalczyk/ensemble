#include "game/show.h"
#include <algorithm>
#include <cmath>

namespace game {
using engine::Font, engine::Ui;
using glm::vec2, glm::vec4;
using namespace sim;

namespace {
constexpr float kFall = 0.55f, kDrawn = 1.5f, kWake = 2.6f, kLive = 11.0f, kSink = 1.9f, kShut = 0.35f, kRise = 0.8f, kBars = 0.125f;
constexpr float kLit = 0.7f, kQuiet = 2.0f;         // a picture is lit after; and nobody has touched anything for
float ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }
uint16_t bit(Tableau t) { return static_cast<uint16_t>(1u << (static_cast<unsigned>(t) - 1)); }     // the title is never a moment
}  // namespace

void Show::newGame(uint16_t alreadySeen, int north) {
    seen = alreadySeen;
    theatre_.north = north;
    due_ = Tableau::Count;
    longNight_ = noSun_ = false;
}

void Show::title() {
    theatre_.open(Tableau::Cave);
    stays_ = true, said_ = since_ = 0;
    go(Phase::Drawn);
}

void Show::begin(Tableau t, bool stays, bool fromDark) {
    if (next_ == t) return;
    seen |= bit(t);
    next_ = t, nextStays_ = stays;
    if (covers()) go(Phase::Shut);                      // from picture to picture without the game between
    else {
        const bool dark = fromDark || (phase_ == Phase::Rise && t_ < 0.05f);
        go(Phase::Fall);
        if (dark) t_ = kFall;
    }
}
// Somebody in the middle of giving orders does not even notice that a picture is coming. If their next click ended it before it was lit, all they would
// ever see of it is a game that goes black for two seconds.
void Show::skip() {
    if (phase_ == Phase::Drawn && t_ < kLit) return;
    if (stays_ && covers()) go(Phase::Live), t_ = 60, alive_ = light_ = 1;
    else leave();
}
void Show::leave() { if (covers() && phase_ != Phase::Shut) stays_ = false, go(Phase::Shut); }

void Show::onEvents(const World& w, int player) {
    auto due = [&](Tableau t, float wait, float patience, bool stays = false) {
        if (!stays && (!wanted || (seen & bit(t)) || due_ != Tableau::Count)) return;
        if (stays && !wanted) return;
        due_ = t, dueStays_ = stays;
        dueAt_ = w.now() + static_cast<uint32_t>(wait * kTicksPerSecond), dueUntil_ = dueAt_ + static_cast<uint32_t>(patience * kTicksPerSecond);
    };
    for (const Event& e : w.events()) {
        if (e.kind == Event::PlayerFallen) due(e.player == player ? Tableau::ColdHearth : Tableau::GoodLand, 0, 1e6f, true);
        if (e.kind == Event::Death && e.type == Type::Mammoth) {
            const Entity* who = w.find(e.who);
            if (who && who->owner == player) due(Tableau::Hunt, 2.2f, 45);      // it has to come down first
        }
        if (e.player != player) continue;
        if (e.kind == Event::Endured) due(Tableau::Sun, 0, 1e6f, true);
        if (e.kind == Event::Arrived) due(Tableau::GoodLand, 0, 1e6f, true);
        if (e.kind == Event::Packed) due(Tableau::Leaving, 0, 25);
        if (e.kind == Event::Strangers) due(Tableau::Strangers, 0, 25);
        if (e.kind == Event::Researched && e.tech == Tech::ToolAge) due(Tableau::Hands, 0, 60);
    }
    const bool longNight = w.longNight() && w.night() && w.map().kind == Land::Valley;
    if (longNight && !longNight_) due(Tableau::Winter, 1.5f, 25);
    longNight_ = longNight;
    const bool noSun = w.sun().dusk == 0 && w.dayTick() > kDayTicks * 27 / 100;        // it would have risen by now
    if (noSun && !noSun_) due(Tableau::Dark, 1.5f, 40);
    noSun_ = noSun;
}

void Show::consider(const World& w, int player, bool waits) {
    if (due_ == Tableau::Count || on() || w.now() < dueAt_) return;
    if (w.now() > dueUntil_) { due_ = Tableau::Count; return; }
    if (!dueStays_ && (waits || quiet_ < kQuiet)) return;
    // Nobody wants a picture while somebody bleeds.
    if (!dueStays_)
        for (const Entity& e : w.entities())
            if (e.type != Type::None && e.owner == player && isHuman(e.type) && e.downed()) return;
    const Tableau t = due_;
    due_ = Tableau::Count;
    begin(t, dueStays_);
}

float Show::house() const { return phase_ == Phase::Fall ? 1 - ease(t_ / kFall) : phase_ == Phase::Rise ? ease(t_ / kRise) : 1; }

void Show::advance(float dt) {
    quiet_ += dt;
    if (!on()) return;
    t_ += dt, since_ += dt;
    const bool cave = theatre_.showing() == Tableau::Cave;
    switch (phase_) {
        case Phase::Off: break;
        case Phase::Fall:
            if (t_ < kFall) return;
            theatre_.open(next_);
            stays_ = nextStays_, next_ = Tableau::Count, said_ = alive_ = light_ = since_ = 0;
            go(Phase::Drawn);
            break;
        case Phase::Drawn:
            alive_ = 0, light_ = ease(t_ / kLit);
            if (t_ > (cave ? 1.0f : kDrawn)) go(Phase::Wake);
            break;
        case Phase::Wake:
            light_ = 1, alive_ = ease(t_ / kWake);
            if (t_ > kWake) go(Phase::Live);
            break;
        case Phase::Live:
            light_ = alive_ = 1;
            if (!stays_ && t_ > kLive) go(Phase::Sink);
            break;
        case Phase::Sink:
            alive_ = std::min(alive_, 1 - ease(t_ / (kSink * 0.7f))), light_ = std::min(light_, 1 - ease((t_ - kSink * 0.72f) / (kSink * 0.28f)));
            if (t_ > kSink) go(next_ != Tableau::Count ? Phase::Fall : Phase::Rise), t_ = next_ != Tableau::Count ? kFall : 0;
            break;
        case Phase::Shut:
            light_ = std::min(light_, 1 - ease(t_ / kShut));
            if (t_ > kShut) go(next_ != Tableau::Count ? Phase::Fall : Phase::Rise), t_ = next_ != Tableau::Count ? kFall : 0;
            break;
        case Phase::Rise: if (t_ > kRise) go(Phase::Off); break;
    }
    if (phase_ == Phase::Wake || phase_ == Phase::Live) said_ += dt;
}

void Show::build(vec2 screen, float dt, DrawList& out) {
    theatre_.build(screen, dt, alive_, theatre_.showing() == Tableau::Cave ? 0 : kBars, light_, out);
}

void Show::rehearse(Tableau t, float at) {
    begin(t, t == Tableau::Cave);
    DrawList none;
    for (float s = -kFall; s < at; s += 0.05f) {
        advance(0.05f);
        if (covers()) theatre_.build({160, 90}, 0.05f, 1, 0, 1, none);
    }
}

// Like the titles of an old film, but painted: what it is, what they would say of it, and what we know.
void Show::draw(Ui& ui, vec2 screen) const {
    if (!covers() || onTitle() || phase_ == Phase::Drawn) return;
    const Words& say = wordsOf(theatre_.showing(), theatre_.north);
    const float u = std::min(screen.y, screen.x / 1.62f) / 900, bar = screen.y * kBars, left = std::max(screen.x / 2 - 730 * u, 24.0f * u), mid = screen.y - bar / 2;
    auto shown = [&](float after) { return ease((said_ - after) / 1.1f) * light_ * (phase_ == Phase::Sink ? alive_ : 1); };
    const float px = 42 * u, wide = ui.paintedWidth(say.title, px);
    ui.painted(say.title, {left, mid + px * 0.5f}, px, {0.80f, 0.42f, 0.17f, shown(0.3f)}, 1.15f);
    const float x = left + std::max(wide, 300 * u) + 54 * u, room = screen.x - x - 30 * u;
    const float w1 = ui.textWidth(say.first, 30 * u), w2 = ui.textWidth(say.second, 24 * u), fit = std::min(1.0f, room / std::max({w1, w2, 1.0f}));
    ui.text(say.first, {x, mid - 9 * u}, 30 * u * fit, {0.90f, 0.84f, 0.72f, shown(1.6f)});
    ui.text(say.second, {x, mid + 26 * u}, 24 * u * fit, {0.70f, 0.64f, 0.54f, shown(3.6f)});
    if (!stays_) {                                      // the valley waits: nobody should have to guess how to get back to it
        const char* back = "The valley waits. Any key or click: back to it";
        ui.text(back, {std::min(left + 1460 * u, screen.x - 24 * u) - ui.textWidth(back, 19 * u), bar / 2 + 7 * u}, 19 * u, {0.62f, 0.56f, 0.46f, 0.85f * shown(0.8f)});
    }
}

}  // namespace game
