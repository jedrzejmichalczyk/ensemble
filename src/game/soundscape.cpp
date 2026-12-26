#include "game/soundscape.h"
#include <algorithm>
#include <cmath>
#include "engine/mesh.h"
#include "game/scene.h"

using namespace sim;

namespace game {

namespace {
glm::vec2 flat(sim::Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }
constexpr int H = 98;       // in a phrase: hold it for one beat more. 99 is a breath
enum Rest { RHorn = 40, RCrowd, RFreeze, RDenied, RHungry, RWildfire };
}  // namespace

Soundscape::Soundscape(engine::Mixer& mixer, int player) : mixer_(mixer), id_(buildSounds(mixer)), me_(player), voices_(buildVoices(mixer)) { last_.fill(-1000); }

float Soundscape::random(float lo, float hi) {
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return lo + (hi - lo) * static_cast<float>(rng_ & 0xFFFF) / 65535.0f;
}

bool Soundscape::rest(int what, double seconds) {
    double& l = last_[static_cast<size_t>(what)];
    if (time_ - l < seconds) return false;
    l = time_;
    return true;
}

void Soundscape::play(S s, float gain, float pan, float pitch, float echo, float delay) {
    mixer_.play(id_[static_cast<size_t>(s)], {gain, pan, pitch, echo, delay});
}

Soundscape::Heard Soundscape::hear(const Camera& cam, glm::vec2 p, float reach) const {
    const glm::vec2 s = (cam.toScreen({p.x, 0, p.y}) - cam.screen * 0.5f) / (cam.screen.y * 0.5f);  // 1 = half the picture's height
    const float past = std::max(0.0f, glm::length(s * glm::vec2(cam.screen.y / cam.screen.x, 1)) - 0.6f) * cam.height * 0.5f;
    const float near = std::clamp(17.0f / cam.height, 0.55f, 1.5f);                                 // closer camera, louder world
    return {near * std::max(0.0f, 1 - past / reach), std::clamp(s.x * 0.45f, -0.9f, 0.9f)};
}

void Soundscape::at(const World& w, const Camera& cam, sim::Vec2 where, S s, float gain, float reach, float echo, float spread) {
    if (!Map::inside(tileOf(where)) || !w.visible(me_, tileOf(where))) return;                      // the fog is silent as well
    const Heard h = hear(cam, flat(where), reach);
    if (h.gain <= 0) return;
    play(s, gain * h.gain, h.pan, random(1 - spread, 1 + spread), echo + (1 - std::min(h.gain, 1.0f)) * 0.3f);
}

void Soundscape::say(const Entity& e, bool child, Say what, int which, float pitch, float gain, float pan, float echo, float delay) {
    const auto& phrases = voices_[child ? 2 : woman(e) ? 1 : 0][static_cast<size_t>(what)];
    mixer_.play(phrases[static_cast<size_t>(which) % phrases.size()], {.gain = gain, .pan = pan, .pitch = pitch, .echo = echo, .delay = delay});
}

void Soundscape::speak(const World& w, const Speech& words, std::span<const sim::Id> chosen) {
    const Entity* e = w.find(sim::Id{words.who});
    if (!e) return;
    if (!isHuman(e->type)) {                    // beasts and things have voices as well
        switch (e->type) {
            case Type::Wolf: play(S::Growl, 0.32f, 0, 1.15f, 0.2f); break;
            case Type::Lion: play(S::Growl, 0.45f, 0, 0.72f, 0.3f); break;
            case Type::Bear: play(S::Growl, 0.45f, 0, 0.62f, 0.3f); break;
            case Type::Mammoth: play(S::Trumpet, 0.38f, 0, 0.9f, 0.5f); break;
            case Type::Deer: play(S::Bleat, 0.32f, 0, 0.9f, 0.2f); break;
            case Type::Hearth: case Type::Campfire: play(S::Ignite, 0.35f, 0, 0.9f, 0.1f); break;
            default: if (isBuilding(e->type)) play(random(0, 1) < 0.5f ? S::Knock0 : S::Knock1, 0.35f, 0, 0.8f, 0.15f); break;
        }
        return;
    }
    say(*e, w.child(*e), words.say, words.which, words.pitch, 0.70f, 0, 0.10f);
    if (words.say != Say::Fight) return;
    int more = 0;
    for (const sim::Id id : chosen)             // one cries it, the others after them
        if (const Entity* o = w.find(id); o && o != e && isHuman(o->type) && !o->downed() && more < 4)
            ++more, say(*o, w.child(*o), Say::Fight, words.which, 0.93f + 0.15f * engine::hash01(o->seed * 5u + 9), 0.34f, random(-0.5f, 0.5f), 0.30f, 0.10f + 0.07f * static_cast<float>(more) + random(0, 0.05f));
}

void Soundscape::phrase(std::initializer_list<int> steps, float beat, float gain, float delay) {
    static constexpr int scale[] = {0, 3, 5, 7, 10};    // A minor pentatonic
    if (const double wait = quietAt_ - time_ - delay; wait > 5) return;      // there is one flute, and somebody is playing it
    else if (wait > 0) delay += static_cast<float>(wait);
    for (const int* s = steps.begin(); s != steps.end(); ++s) {
        if (*s < 90) {
            float hold = beat * 1.05f;
            for (const int* n = s + 1; n != steps.end() && *n == H; ++n) hold += beat;
            const int octave = (*s + 50) / 5 - 10, degree = (*s + 50) % 5;
            const float semis = static_cast<float>(octave * 12 + scale[degree]);
            mixer_.play(id_[static_cast<size_t>(S::LongFlute)], {gain * random(0.75f, 0.9f), -0.15f, std::pow(2.0f, semis / 12), 0.45f, delay, s + 1 == steps.end() ? hold * 1.8f : hold});
        }
        delay += beat * random(0.95f, 1.06f);
    }
    quietAt_ = time_ + delay + 0.4;
}

void Soundscape::hum(int step, float seconds, float gain, float delay) {
    static constexpr int scale[] = {0, 3, 5, 7, 10};
    for (const int s : {step, step + 3}) {              // a fifth, or what the scale has for one
        const int octave = (s + 50) / 5 - 10, degree = (s + 50) % 5;
        mixer_.play(id_[static_cast<size_t>(S::Men)], {gain * (s == step ? 1.0f : 0.75f), 0.2f, std::pow(2.0f, static_cast<float>(octave * 12 + scale[degree]) / 12), 0.5f, delay + random(0, 0.05f), seconds});
    }
}

void Soundscape::beats(const char* pattern, float beat, float gain, float delay) {
    for (const char* c = pattern; *c; ++c, delay += beat)
        if (*c != '.') play(*c == 'X' ? S::DrumLow : S::Drum, gain * random(0.8f, 1.0f), 0.15f, random(0.98f, 1.02f), 0.30f, delay);
}

void Soundscape::onEvents(const World& w, const Camera& cam) {
    for (const Body& b : w.bodies())
        if (b.kind == Body::Ball && !b.asleep && w.now() % 7 == b.serial % 7)
            if (const float v = length(b.speed).toFloat(); v > 0.9f) at(w, cam, b.at.flat(), S::Rumble, std::min(0.25f + v * 0.13f, 1.0f), 16, 0.1f, 0.15f);
    auto pick = [&](S first, int n) { return static_cast<S>(static_cast<int>(first) + std::min(n - 1, static_cast<int>(random(0, static_cast<float>(n))))); };
    for (const Event& e : w.events()) {
        const bool mine = e.player == me_;
        switch (e.kind) {
            case Event::Strike: {
                const Entity* t = w.find(e.target);
                switch (e.type) {
                    case Type::Tree: at(w, cam, e.at, pick(S::Chop0, 3), t && t->felled() ? 0.45f : 0.6f, 9, 0.12f, 0.1f); break;
                    case Type::BerryBush: case Type::Hazel: case Type::Reeds: case Type::Snare: at(w, cam, e.at, pick(S::Rustle0, 2), 0.35f, 4, 0); break;
                    case Type::Flint: at(w, cam, e.at, pick(S::Knock0, 2), 0.4f, 8, 0.1f, 0.12f); break;
                    case Type::Carcass: at(w, cam, e.at, S::Cut, 0.35f, 4, 0); break;
                    default:
                        if (t && isBuilding(e.type) && !t->built() && (isDug(e.type) || t->progress < 0)) {
                            if (w.frozen(tileOf(t->pos))) at(w, cam, e.at, pick(S::Knock0, 2), 0.25f, 8, 0.1f, 0.12f);      // like stone
                            at(w, cam, e.at, pick(S::Dig0, 2), 0.5f, 8, 0.05f, 0.12f);
                        } else if (isBuilding(e.type)) at(w, cam, e.at, pick(S::Mallet0, 2), 0.5f, 8, 0.1f, 0.12f); break;
                }
                break;
            }
            case Event::TreeCracks: at(w, cam, e.at, S::Creak, 0.8f, 14, 0.2f); break;
            case Event::TreeLands: at(w, cam, e.at, S::Crash, 1.0f, 18, 0.3f); break;
            case Event::Dived: at(w, cam, e.at, S::Splash, 0.7f, 12, 0.08f); break;
            case Event::Meeting: if (mine) { phrase({0, 2, 4, 5, 99, 4, 5, 7}, 0.34f, 0.5f); beats("X.xxX.xxX.xx", 0.22f, 0.45f, 0.3f); } break;
            case Event::Eve: if (mine) phrase({0, 2, 4, 99, 5}, 0.42f, 0.4f); break;
            case Event::Fading: if (mine) phrase({4, 2, 1, 0}, 0.5f, 0.4f); break;
            case Event::Aged: case Event::Parted: break;
            case Event::NoFat: if (mine) phrase({2, 0, -1}, 0.45f, 0.4f); break;
            case Event::North: if (mine) { beats("X...x...X...x", 0.4f, 0.5f, 0.6f); phrase({0, 2, 4, 5, 99, 7}, 0.45f, 0.4f, 1.0f); } break;
            case Event::Endured: if (mine) { phrase({0, 2, 4, 5, 7, 99, 5, 7, 9}, 0.36f, 0.55f); play(S::Cheer, 0.6f, 0, 1, 0.3f, 2.5f); } break;
            case Event::FishCaught: at(w, cam, e.at, S::SplashBig, 0.6f, 7, 0.05f); break;
            case Event::FishMissed: at(w, cam, e.at, S::Splash, 0.5f, 7, 0.05f); break;
            case Event::Deposit: at(w, cam, e.at, e.type == Type::Tree ? S::Clunk : e.type == Type::Flint ? S::Knock0 : S::Drop, 0.4f, 5, 0.02f); break;
            case Event::Launch:
                at(w, cam, e.at, S::Whoosh, 0.5f, 7, 0.05f);
                if (random(0, 1) < 0.4f) at(w, cam, e.at, pick(S::Grunt0, 2), 0.45f, 7, 0.08f, 0.1f);
                break;
            case Event::Missed: at(w, cam, e.at, e.type == Type::Tree ? S::Tap : e.type == Type::None ? S::Drop : S::Knock0, 0.35f, 7, 0.05f, 0.1f); break;
            case Event::Kindled: at(w, cam, e.at, S::Ignite, 0.9f, 12, 0.1f); break;
            case Event::Lightning: if (mine) play(S::Crash, 0.9f, hear(cam, flat(e.at), 60).pan, 0.55f, 0.8f); break;
            case Event::Wildfire: if (mine && rest(RWildfire, 12)) beats("XX.XX.XX", 0.16f, 0.6f); break;
            case Event::Heaved: at(w, cam, e.at, S::Grunt0, 0.8f, 10, 0.1f, 0.1f); break;
            case Event::Pitfall:                                    // the twigs give way, then the bottom
                at(w, cam, e.at, S::Crash, 0.55f, 16, 0.1f, 0.1f);
                at(w, cam, e.at, S::Thud, 0.8f, 16, 0.2f, 0.1f);
                if (mine) beats("xX", 0.16f, 0.6f, 0.5f);
                break;
            case Event::Escaped: at(w, cam, e.at, S::Dig0, 0.6f, 10, 0.05f); break;
            case Event::Unearthed: at(w, cam, e.at, S::Hiss, 0.5f, 12, 0.05f); at(w, cam, e.at, S::Dig0, 0.6f, 10, 0.05f); break;
            case Event::Willing: case Event::SetOut: case Event::CalledOff: break;          // whoever pressed the button has heard it
            case Event::TakenDown: at(w, cam, e.at, e.type == Type::Campfire ? S::Splash : S::Crash, 0.3f, 8, 0.1f, 0.1f); break;
            case Event::Crushed: at(w, cam, e.at, S::Crash, 0.8f, 20, 0.2f, 0.1f); break;
            case Event::Breached: at(w, cam, e.at, S::Crash, 0.8f, 20, 0.2f, 0.1f); if (mine && rest(RHorn, 14)) play(S::Horn, 0.6f, 0, 1, 0.5f, 0.3f); break;
            case Event::Rockfall: at(w, cam, e.at, S::Crash, 0.7f, 30, 0.5f); break;
            case Event::Bump: {
                const float hard = std::min(static_cast<float>(e.value) / 60, 1.0f);
                at(w, cam, e.at, w.map().water(tileOf(e.at)) ? S::SplashBig : e.type == Type::Tree || isBuilding(e.type) ? S::Clunk : S::Thud, 0.35f + 0.65f * hard, 14, 0.15f, 0.12f);
                if (e.type == Type::None && hard > 0.4f) at(w, cam, e.at, pick(S::Knock0, 2), 0.4f * hard, 12, 0.2f, 0.12f);
                break;
            }
            case Event::Spotted: case Event::Ambushed: if (mine && rest(RHorn, 14)) { play(S::Horn, 0.8f, 0, 1.1f, 0.5f); beats("X.X.XxX.X.XxX", 0.19f, 0.5f, 0.7f); } break;
            case Event::Broke: if (!e.value) at(w, cam, e.at, S::Cry, 0.7f, 14, 0.2f, 0.12f); break;
            case Event::Stalked:
                if (rest(20 + index(e.type), 3)) at(w, cam, e.at, e.type == Type::Lion ? S::Roar : S::Growl, 0.9f, 20, 0.35f, e.type == Type::Bear ? 0.02f : 0.15f);
                break;
            case Event::DrivenOff: if (rest(20 + index(e.type), 3)) at(w, cam, e.at, e.type == Type::Wolf ? S::Yelp : S::Growl, 0.6f, 14, 0.2f, 0.1f); break;
            case Event::Impaled: at(w, cam, e.at, S::Clunk, 0.9f, 14, 0.1f, 0.1f); break;
            case Event::Tale: if (mine) { beats("X..x..X..x..X..x..X..x..X", 0.3f, 0.4f, 0.4f); if (w.player(me_).has(Tech::Flute)) phrase({0, 2, 4, 5, 99, 4, 2, 99, 4, 5, 7, 99, 5, 4, 2, 0}, 0.42f, 0.5f, 0.6f); } break;
            case Event::Buried: if (mine) { play(S::Lament, 0.55f, 0, 1.12f, 0.6f, 0.2f); phrase({4, 2, 1, 0, 99, 2, 1, 0}, 0.6f, 0.45f); } break;
            case Event::Unburied: if (mine) play(S::Lament, 0.7f, 0, 0.8f, 0.7f, 0.2f); break;
            case Event::Beaded: if (mine) phrase({4, 5}, 0.3f, 0.35f); break;
            case Event::Gave: case Event::Given: if (mine) phrase({0, 2, 4, 99, 4, 2, 4}, 0.32f, 0.45f); break;
            case Event::Befriended: if (mine) { if (e.value) { phrase({0, 2, 4, 5, 99, 4, 5, 7}, 0.34f, 0.5f, 1.5f); beats("X.xxX.xxX.xx", 0.22f, 0.5f, 1.5f); } else phrase({4, 2, 1, -1}, 0.5f, 0.45f); } break;
            case Event::Slighted: if (mine) phrase({2, 1, 0}, 0.45f, 0.35f); break;
            case Event::Asks: case Event::Smoke: if (mine) phrase({2, 1, 99, 2, 0}, 0.45f, 0.4f); break;
            case Event::Painted: if (mine) phrase({0, 4, 5}, 0.4f, 0.45f); break;
            case Event::Clash: at(w, cam, e.at, e.value ? S::Clunk : S::Tap, 0.55f, 9, 0.08f, 0.12f); break;
            case Event::Hit:
                at(w, cam, e.at, S::Thud, 0.6f, 8, 0.08f);
                switch (e.type) {
                    case Type::Gatherer: case Type::Hunter: at(w, cam, e.at, pick(S::Grunt0, 2), 0.7f, 10, 0.1f, 0.12f); break;
                    case Type::Deer: at(w, cam, e.at, S::Bleat, 0.5f, 10, 0.15f); break;
                    case Type::Wolf: at(w, cam, e.at, S::Yelp, 0.5f, 10, 0.15f); break;
                    case Type::Lion: case Type::Bear: if (rest(e.type == Type::Lion ? 1 : 2, 1.5)) at(w, cam, e.at, S::Growl, 0.7f, 12, 0.15f); break;
                    case Type::Mammoth: if (rest(3, 2.5)) at(w, cam, e.at, S::Trumpet, 0.8f, 20, 0.4f); break;
                    default: break;
                }
                break;
            case Event::Death:
                if (mine && isHuman(e.type)) {
                    play(S::Lament, 0.9f, 0, 1, 0.5f, 0.3f);
                    beats("X...X.....X", 0.42f, 0.55f, 0.2f);
                } else if (isAnimal(e.type)) at(w, cam, e.at, e.type == Type::Mammoth ? S::Trumpet : e.type == Type::Deer ? S::Bleat : e.type == Type::Wolf ? S::Yelp : e.type == Type::Seal ? S::SplashBig : S::Growl, 0.8f, 16, 0.35f, 0.02f);
                else if (isBuilding(e.type)) at(w, cam, e.at, S::Crash, 0.9f, 16, 0.2f);
                break;
            case Event::PlayerFallen: mine ? play(S::Lament, 1, 0, 0.84f, 0.7f, 2) : beats("X.xxX.xxX.xxX", 0.17f, 0.6f, 0.5f); break;
            case Event::Downed: if (mine) { play(S::Cry, 0.8f, hear(cam, flat(e.at), 40).pan, random(0.9f, 1.15f), 0.4f); beats("XX..XX..XX", 0.21f, 0.75f, 0.3f); } break;
            case Event::Saved: if (mine) phrase({0, 2, 4}, 0.22f, 0.5f); break;
            case Event::Born: if (mine) { play(S::Baby, 0.7f, hear(cam, flat(e.at), 40).pan, 1, 0.15f); phrase({0, 1, 2, 4, 5}, 0.26f, 0.4f, 2.2f); } break;
            case Event::Grown: if (mine) phrase({2, 4, 5}, 0.24f, 0.45f); break;
            case Event::Trained: if (mine) { beats("X.xX", 0.2f, 0.6f); play(S::Cheer, 0.4f, 0, 1, 0.2f, 0.7f); } break;
            case Event::Researched: if (mine) {
                phrase({0, 2, 3, 4, 99, 3, 5}, 0.27f, 0.55f);
                if (e.tech == Tech::ToolAge) { beats("X.xxX.xxX.xxX.xxX", 0.2f, 0.7f, 0.2f); play(S::Cheer, 0.8f, 0, 1, 0.3f, 3.4f); }
                break;
            } break;
            case Event::Placed: if (mine) at(w, cam, e.at, S::Drop, 0.7f, 12, 0.02f); break;
            case Event::Built: if (mine) { at(w, cam, e.at, S::Clunk, 0.7f, 20, 0.1f); beats("xX", 0.16f, 0.5f, 0.15f); } break;
            case Event::Meal: if (mine) { beats("x..x.xX", 0.2f, 0.4f); phrase({4, 3, 2, 0}, 0.34f, 0.35f, 0.4f); } break;
            case Event::Hungry: if (mine && rest(RHungry, 5)) phrase({1, 0, -2}, 0.5f, 0.45f); break;
            case Event::UnderAttack: if (mine && rest(RHorn, 14)) { play(S::Horn, 0.8f, 0, 1, 0.5f); beats("X.X.XxX.X.XxX", 0.19f, 0.5f, 0.7f); } break;
            case Event::FireOut: if (mine) { at(w, cam, e.at, S::Hiss, 0.8f, 30, 0.1f); phrase({2, 1, -1}, 0.4f, 0.4f, 0.8f); } break;
            case Event::FireLit: if (mine) at(w, cam, e.at, S::Ignite, 0.8f, 16, 0.05f); break;
            case Event::Freezing: if (mine && rest(RFreeze, 12)) phrase({-1, -3}, 0.6f, 0.4f); break;
            case Event::Denied: if (mine && rest(RDenied, 0.3)) play(S::Mallet0, 0.35f, 0, 0.6f); break;
            case Event::Strangers: if (mine) { play(S::Horn, 0.6f, 0, 0.8f, 0.8f); beats("X...X...X", 0.4f, 0.5f, 1.2f); } break;
            case Event::Joined: case Event::Paired: case Event::Courting: case Event::Moved: if (mine) phrase({0, 2, 4, 2}, 0.3f, 0.45f); break;
            case Event::Rumour: if (mine) phrase({0, 2, 1, 0}, 0.4f, 0.35f); break;
            case Event::LowFire: if (mine) phrase({2, 0, -1}, 0.4f, 0.45f); break;
            case Event::Robbed: if (mine && rest(RHorn, 14)) { play(S::Horn, 0.8f, 0, 1.1f, 0.5f); beats("XXX.XXX", 0.16f, 0.5f, 0.7f); } break;
            case Event::Looted: case Event::Recovered: if (mine) { beats("X.xX", 0.18f, 0.55f); play(S::Cheer, 0.5f, 0, 1, 0.2f, 0.6f); } break;
            case Event::Stolen: if (mine) phrase({2, 1, -1}, 0.4f, 0.45f); break;
            case Event::Packed: if (mine) { beats("X.xX.xX.xX.x", 0.22f, 0.6f); phrase({0, 2, 4, 2, 5}, 0.3f, 0.45f, 0.6f); } break;
            case Event::Slipped: at(w, cam, e.at, S::Cry, 0.9f, 18, 0.1f, 0.1f); break;
            case Event::Tumbled: at(w, cam, e.at, S::Thud, 0.9f, 16, 0.1f, 0.12f); break;
            case Event::StormComing: if (mine) beats("X..X....X", 0.5f, 0.5f); break;
            case Event::ColdEmbers: if (mine) { play(S::Hiss, 0.6f); phrase({2, 1, -1}, 0.4f, 0.4f, 0.5f); } break;
            case Event::Arrived: if (mine) { phrase({0, 2, 3, 4, 99, 3, 5}, 0.3f, 0.6f); beats("X.xxX.xxX.xxX.xxX", 0.2f, 0.7f, 0.3f); play(S::Cheer, 0.9f, 0, 1, 0.3f, 2.5f); } break;
            case Event::Lean: if (mine && e.value > 1) phrase({1, 0, -2}, 0.5f, 0.4f); break;
            case Event::Herds: if (mine) { play(S::Horn, 0.5f, 0, 1.1f, 0.4f); beats("X.X.X.XxX.XxXxX", 0.17f, 0.55f, 0.6f); } break;
            case Event::Marrow: case Event::Snared: case Event::Spoiled: case Event::NoWork: case Event::Sick: break;
        }
    }
}

void Soundscape::update(const World& w, const Camera& cam, float dt, bool paused) {
    if (paused) dt = 0;
    time_ += dt;
    const float hush = paused ? 0.35f : 1.0f;
    const bool night = w.dark(), winter = w.winter();

    // --- places: how much fire and water is close to the middle of the picture
    float fire = 0, firePan = 0, water = 0, waterPan = 0;
    for (const Entity& e : w.entities()) {
        if (!(e.type == Type::Hearth || e.type == Type::Campfire)) continue;
        if (!e.lit() || !w.visible(me_, tileOf(e.pos))) continue;
        const Heard h = hear(cam, flat(e.pos), 5);
        const float g = h.gain * (e.type == Type::Hearth ? 0.32f : 0.22f);
        if (g > fire) { fire = g; firePan = h.pan; }
    }
    float blaze = 0;
    for (const uint16_t i : w.burning()) {
        const Tile t{i % Map::N, i / Map::N};
        if (!w.visible(me_, t)) continue;
        const Heard h = hear(cam, flat(center(t)), 9);
        blaze += h.gain;
        if (h.gain * 0.5f > fire) { fire = h.gain * 0.5f; firePan = h.pan; }
    }
    fire = std::min(fire + blaze * 0.03f, 1.0f);
    for (int i = 0; i < 64; ++i) {
        const glm::vec2 px((static_cast<float>(i % 8) + 0.5f) / 8 * cam.screen.x, (static_cast<float>(i / 8) + 0.5f) / 8 * cam.screen.y);
        const glm::vec3 g = cam.atHeight(px, 0);
        const Tile t{static_cast<int>(std::floor(g.x)), static_cast<int>(std::floor(g.z))};
        if (!Map::inside(t) || !w.explored(me_, t) || !w.map().water(t)) continue;
        water += 1;
        waterPan += px.x / cam.screen.x * 2 - 1;
    }
    auto loop = [&](S s, float gain, float pan = 0) { mixer_.loop(id_[static_cast<size_t>(s)], gain * hush, pan); };
    loop(S::FireLoop, fire, firePan * 0.6f);
    loop(S::WaterLoop, std::min(0.20f, water / 64 * 0.7f), water > 0 ? waterPan / water * 0.6f : 0);
    loop(S::WindLoop, (winter ? 0.22f : night ? 0.06f : 0.08f) + 0.14f * length(w.wind()).toFloat() + 0.35f * w.storm({sim::Fixed(static_cast<int>(cam.target.x)), sim::Fixed(static_cast<int>(cam.target.y))}).toFloat());
    loop(S::CricketLoop, night && !winter ? 0.16f : 0, 0.3f);
    if (paused) return;

    // --- voices of the valley
    if ((untilBird_ -= dt) < 0) {
        untilBird_ = night ? random(12, 30) : random(2.5f, 9);
        if (!winter) {
            const float pan = random(-0.8f, 0.8f);
            if (night) play(S::Owl, 0.35f, pan, random(0.9f, 1.05f), 0.7f);
            else play(random(0, 1) < 0.5f ? S::Bird0 : S::Bird1, random(0.12f, 0.35f), pan, random(0.85f, 1.2f), 0.35f);
        }
    }
    if (night && (untilHowl_ -= dt) < 0) {
        untilHowl_ = random(22, 55);
        const Entity* wolf = nullptr;           // the nearest pack answers from where it really is
        float best = 1e9f;
        for (const Entity& e : w.entities())
            if (e.type == Type::Wolf)
                if (const float d = glm::distance(flat(e.pos), cam.target); d < best) { best = d; wolf = &e; }
        if (wolf) {
            const float gain = std::clamp(1 - best / 80, 0.12f, 0.8f), pan = hear(cam, flat(wolf->pos), 40).pan;
            play(S::Howl, gain, pan, random(0.92f, 1.05f), 0.9f);
            if (random(0, 1) < 0.7f) play(S::Howl, gain * 0.6f, pan * 0.7f, random(1.08f, 1.2f), 0.9f, random(1.2f, 2.2f));
        }
    }
    if ((untilChat_ -= dt) < 0) {               // and people talk, most of all round the fire of an evening
        const Entity* first = nullptr;
        const Entity* second = nullptr;
        int seen = 0;
        const auto near = [&](const Entity& e) { return hear(cam, flat(e.pos), 4).gain > 0.4f; };
        const auto free = [&](const Entity& e) { return isHuman(e.type) && !e.within && !e.downed() && w.visible(me_, tileOf(e.pos)) && e.task != Task::Rest && !e.scared(w.now()) && near(e); };
        for (const Entity& e : w.entities())
            if (free(e) && random(0, static_cast<float>(++seen)) < 1) first = &e;
        if (first)
            for (const Entity& e : w.entities())
                if (&e != first && e.owner == first->owner && free(e) && distance(e.pos, first->pos).toFloat() < 4) second = &e;
        untilChat_ = second ? random(3.5f, 9) : random(10, 22);
        if (first && (second || random(0, 1) < 0.4f) && w.player(me_).grief <= 0) {
            const auto one = [&](const Entity& e, float delay) {
                const Heard h = hear(cam, flat(e.pos), 6);
                const int which = static_cast<int>(random(0, 99));
                const float pitch = 0.93f + 0.15f * engine::hash01(e.seed * 5u + 9);
                say(e, w.child(e), second ? Say::Chat : Say::Yes, which, pitch, 0.17f * h.gain, h.pan, 0.22f, delay);
                return delay + lasts(phraseOf(second ? Say::Chat : Say::Yes, which)) / pitch;
            };
            const float pause = one(*first, 0) + random(0.15f, 0.5f);
            if (second && random(0, 1) < 0.75f) one(*second, pause);
        }
    }
    std::vector<uint32_t> now;
    for (const Entity& e : w.entities()) {      // a beast that turns on somebody says so first
        if (!isAnimal(e.type) || e.task != Task::Attack) continue;
        now.push_back(e.id.v);
        if (std::find(fighting_.begin(), fighting_.end(), e.id.v) != fighting_.end()) continue;
        const S s = e.type == Type::Lion ? S::Roar : e.type == Type::Mammoth ? S::Trumpet : S::Growl;
        if (rest(10 + index(e.type), 1.2)) at(w, cam, e.pos, s, e.type == Type::Wolf ? 0.5f : 0.95f, 18, 0.3f);
    }
    fighting_ = std::move(now);

    // --- music: seldom, so that it stays special
    if (known_ && night != night_) {
        if (night) { phrase({4, 3, 99, 2, 0, 99, -1, 0}, 0.55f, 0.42f, 0.5f); hum(0, 3.4f, 0.16f, 0.5f); beats("X.......X.......X", 0.55f, 0.35f, 0.5f); }
        else phrase({0, 2, 4, 99, 5, 4, 5, 99, 7}, 0.42f, 0.42f, 0.5f);
        untilMusic_ = 45;
    }
    night_ = night;
    known_ = true;
    if ((untilMusic_ -= dt) < 0 && time_ > quietAt_) {
        untilMusic_ = random(45, 95);
        const int tune = static_cast<int>(random(0, 5.99f));
        const float g = 0.32f, beat = night || winter ? 0.62f : 0.46f;
        if (w.player(me_).grief > 0) phrase({2, 1, 0, 99, 99, 1, 0, -2}, 0.75f, g);
        else if (tune >= 4) {                       // the tune of the title, see score.cpp
            if (tune == 4) phrase({0, H, 3, 4, 3, H, H, 99, 2, 3, 1, H, 0}, beat, g);
            else phrase({0, H, 3, 5, 4, H, 3, 99, 2, 1, 2, H, 0}, beat, g);
            hum(0, beat * 7, 0.13f), hum(-1, beat * 3.8f, 0.13f, beat * 8), hum(0, beat * 4, 0.13f, beat * 12);
        }
        else if (tune == 0) phrase({0, 2, 3, 2, 99, 4, 3, 2, 0}, beat, g);
        else if (tune == 1) phrase({4, 5, 4, 3, 99, 2, 3, 99, 0}, beat, g);
        else if (tune == 2) phrase({0, 0, 1, 2, 99, 99, 2, 1, 0, -1, 0}, beat, g);
        else phrase({7, 5, 4, 99, 5, 4, 2, 99, 3, 2, 0}, beat, g);
        if (!night && random(0, 1) < 0.5f) beats("X..x..X.x...X..x..X.x", beat / 2, 0.22f, beat);
    }
}

void Soundscape::silence() {
    for (S s : {S::FireLoop, S::WaterLoop, S::WindLoop, S::CricketLoop}) mixer_.loop(id_[static_cast<size_t>(s)], 0);
}

}  // namespace game
