// The music of the title and of the great moments, played by the game itself on what people had then: bone, skin, stone,
// breath and voices. One tune runs through all of it: whole when they arrive, broken off when nobody is left to sing it.
#pragma once
#include <array>
#include <vector>
#include "game/sounds.h"
#include "game/theatre.h"

namespace game {

class Score {
public:
    Score(engine::Mixer& mixer, const std::array<int, static_cast<size_t>(S::Count)>& id) : mixer_(mixer), id_(id) {}
    // Which picture is on the stage, Count for none, and how many seconds ago its curtain rose.
    void update(Tableau now, float since, float dt, bool ending);

private:
    struct Note { float at; S s; float gain, pan, pitch, echo, hold; };
    struct Style { float gain, pan = 0, echo = 0.35f, pitch = 1, legato = 1.05f; };
    // Beats divided by spaces: a number is a step of the pentatonic from A, 0+3 two at once, x and X a light and a heavy blow,
    // - holds on, and . is a rest. Returns when it is over.
    float play(S s, const char* notes, float beat, float at, Style style);
    void hit(S s, float at, Style style);
    void compose(Tableau t);
    void verse(int n);                              // the cave goes on for as long as somebody looks at it
    void drone(float gain, float fire = 0, float wind = 0, float crickets = 0) { bed_ = {gain, fire, wind, crickets}; }
    float random(float lo, float hi);

    engine::Mixer& mixer_;
    std::array<int, static_cast<size_t>(S::Count)> id_;
    std::vector<Note> sheet_;                       // still to be played, the last first
    std::array<float, 4> bed_{}, bedNow_{};         // what sounds underneath all the time
    Tableau now_ = Tableau::Count;
    float over_ = 0, said_ = 0, drip_ = 0;          // how long this verse takes, and when it began
    int verse_ = 0;
    uint32_t rng_ = 4242;
};

}  // namespace game
