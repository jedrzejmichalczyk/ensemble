// The great moments, seen from an eye that stands in the land. Each is a stage of its own: a piece of country, an hour
// with its colours, and people who do what they are told. Nothing here touches the game.
#pragma once
#include <memory>
#include <vector>
#include "game/scene.h"

namespace game {

enum class Tableau : uint8_t {
    Cave,           // the title: out of the mouth of a cave into the ice age
    Morning,        // a valley nobody has seen before
    Leaving,        // a tribe gives up its land
    Winter,         // the first long night
    Strangers,      // somebody on the ridge
    Hunt,           // the first mammoth
    Hands,          // the wall is painted
    GoodLand,       // the other side of the mountains
    ColdHearth,     // nobody left
    North,          // on the way to the next land; each looks and is called otherwise, see Theatre::north
    Dark,           // the first day on which the sun does not rise
    Sun,            // ... and the one on which it does, at the edge of the sea
    Count
};
const char* nameOf(Tableau t);                          // for the studio
struct Words { const char* title; const char* first; const char* second; };
const Words& wordsOf(Tableau t, int north);             // what is said over it

class Theatre {
public:
    explicit Theatre(const Models& m);
    ~Theatre();
    void open(Tableau t);                               // raises the land; takes a moment
    Tableau showing() const;
    int north = 1;                                      // how far, for the pictures that ask
    float age() const;                                  // seconds since it was opened
    glm::vec3 onRock() const;                           // how far the wall of the cave has moved in the last picture: pixels aside and down, and its scale
    // alive: 0 a drawing on rock .. 1; house: 0 dark .. 1; bars: black above and below, as a share of the height
    void build(glm::vec2 screen, float dt, float alive, float bars, float house, DrawList& out);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace game
