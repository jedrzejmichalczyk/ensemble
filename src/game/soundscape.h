// Listens to the world and plays it: work, beasts, weather, and the tribe's own music.
#pragma once
#include <span>
#include "game/camera.h"
#include "game/sounds.h"
#include "sim/world.h"

namespace game {

class Soundscape {
public:
    Soundscape(engine::Mixer& mixer, int player);
    void onEvents(const sim::World& w, const Camera& cam);              // after every tick, before clearEvents()
    void update(const sim::World& w, const Camera& cam, float dt, bool paused);
    void tap() { mixer_.play(id_[static_cast<size_t>(S::Tap)], {.gain = 0.7f, .echo = 0.05f, .bus = 2}); }      // an order was given, or something was pressed
    void refuse() { for (const float late : {0.0f, 0.09f}) mixer_.play(id_[static_cast<size_t>(S::Tap)], {.gain = 0.8f, .pitch = 0.52f, .echo = 0.03f, .delay = late, .bus = 2}); }     // ... and cannot be done: two dull knocks
    void speak(const sim::World& w, const Speech& words, std::span<const sim::Id> chosen);       // whoever is chosen answers, and shouts are taken up
    void silence();                                                     // fade its places out while something else has the stage
    const std::array<int, static_cast<size_t>(S::Count)>& ids() const { return id_; }

private:
    struct Heard { float gain, pan; };
    void play(S s, float gain, float pan = 0, float pitch = 1, float echo = 0.05f, float delay = 0);
    Heard hear(const Camera& cam, glm::vec2 at, float reach) const;     // reach: how far beyond the picture it carries
    void say(const sim::Entity& e, bool child, Say what, int which, float pitch, float gain, float pan, float echo, float delay = 0);
    void at(const sim::World& w, const Camera& cam, sim::Vec2 where, S s, float gain, float reach, float echo, float spread = 0.08f);
    void phrase(std::initializer_list<int> steps, float beat, float gain, float delay = 0);  // on the flute, pentatonic
    void hum(int step, float seconds, float gain, float delay = 0);                          // two men on a fifth
    void beats(const char* pattern, float beat, float gain, float delay = 0);                // X low, x high, . rest
    bool rest(int what, double seconds);                                // true at most once per so many seconds
    float random(float lo, float hi);

    engine::Mixer& mixer_;
    std::array<int, static_cast<size_t>(S::Count)> id_;
    int me_;
    double time_ = 0, quietAt_ = 0;                                     // quietAt_: when the flute has finished
    std::array<double, 64> last_;
    std::vector<uint32_t> fighting_;                                    // beasts that have already growled
    float untilMusic_ = 14, untilBird_ = 3, untilHowl_ = 20, untilChat_ = 6;
    Voices voices_;
    bool night_ = false, known_ = false;
    uint32_t rng_ = 77;
};

}  // namespace game
