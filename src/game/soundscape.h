// Listens to the world and plays it: work, beasts, weather, and the tribe's own music.
#pragma once
#include "game/camera.h"
#include "game/sounds.h"
#include "sim/world.h"

namespace game {

class Soundscape {
public:
    Soundscape(engine::Mixer& mixer, int player);
    void onEvents(const sim::World& w, const Camera& cam);              // after every tick, before clearEvents()
    void update(const sim::World& w, const Camera& cam, float dt, bool paused);
    void tap() { play(S::Tap, 0.7f); }                                  // an order was given
    void silence();                                                     // fade the world out, for the title and between games

private:
    struct Heard { float gain, pan; };
    void play(S s, float gain, float pan = 0, float pitch = 1, float echo = 0.05f, float delay = 0);
    Heard hear(const Camera& cam, glm::vec2 at, float reach) const;     // reach: how far beyond the picture it carries
    void at(const sim::World& w, const Camera& cam, sim::Vec2 where, S s, float gain, float reach, float echo, float spread = 0.08f);
    void phrase(std::initializer_list<int> steps, float beat, float gain, float delay = 0);  // on the flute, pentatonic
    void beats(const char* pattern, float beat, float gain, float delay = 0);                // X low, x high, . rest
    bool rest(int what, double seconds);                                // true at most once per so many seconds
    float random(float lo, float hi);

    engine::Mixer& mixer_;
    std::array<int, static_cast<size_t>(S::Count)> id_;
    int me_;
    double time_ = 0;
    std::array<double, 64> last_;
    std::vector<uint32_t> fighting_;                                    // beasts that have already growled
    float untilMusic_ = 14, untilBird_ = 3, untilHowl_ = 20;
    bool night_ = false, known_ = false;
    uint32_t rng_ = 77;
};

}  // namespace game
