// When a great moment is shown, and how it comes and goes: the game goes dark, a drawing on rock is lit, the drawing
// wakes, lives for a few breaths and sinks back into the rock. The game waits meanwhile; any key ends it.
#pragma once
#include "engine/ui.h"
#include "game/theatre.h"
#include "sim/world.h"

namespace game {

class Show {
public:
    explicit Show(const Models& m) : theatre_(m) {}

    bool wanted = true;                                 // the player may have had enough of them
    uint16_t seen = 0;                                   // which have been shown in this game; kept with the saves
    void newGame(uint16_t alreadySeen, int north);

    void title();                                       // the cave; it stays until something else is asked for
    // stays: until leave(), for the last picture of a game. fromDark: there is nothing on the screen that would have to go first
    void begin(Tableau t, bool stays = false, bool fromDark = false);
    void then(Tableau t) { next_ = t, nextStays_ = t == Tableau::Cave; }                    // when this one is over; it does not count as seen
    void skip();                                        // somebody has seen enough: on to what comes next. Before the picture is lit it does nothing: they have not seen it
    void leave();                                       // the curtain, now
    void onEvents(const sim::World& w, int player);     // looks for moments worth a picture; call it every tick
    void busy() { quiet_ = 0; }                         // the player has just done something: nobody is torn away from the middle of it
    void consider(const sim::World& w, int player, bool waits);     // ... and begins one when the time is right; call it every frame. waits: the player is deciding something

    bool on() const { return phase_ != Phase::Off; }                                    // the game has to wait
    bool covers() const { return on() && phase_ != Phase::Fall && phase_ != Phase::Rise; }   // the stage has the screen
    bool speaking() const { return on() && phase_ != Phase::Rise && !onTitle() && !(stays_ && spoken()); }       // nobody else may
    bool stays() const { return covers() && stays_ && !onTitle(); }
    bool onTitle() const { return covers() && theatre_.showing() == Tableau::Cave; }
    float house() const;                                // light on the game while the curtain falls or rises
    Tableau showing() const { return covers() ? theatre_.showing() : Tableau::Count; }
    float light() const { return light_; }
    float since() const { return since_; }              // seconds since the curtain rose
    bool ending() const { return phase_ == Phase::Sink || phase_ == Phase::Shut; }
    glm::vec3 onRock() const { return theatre_.onRock(); }

    void build(glm::vec2 screen, float dt, DrawList& out);      // only while it covers the game
    void advance(float dt);                                     // ... and this always
    void draw(engine::Ui& ui, glm::vec2 screen) const;          // the words
    void rehearse(Tableau t, float at);                         // for the studio: as it stands so many seconds after the curtain rose

private:
    enum class Phase : uint8_t { Off, Fall, Drawn, Wake, Live, Sink, Shut, Rise } phase_ = Phase::Off;
    void go(Phase p) { phase_ = p, t_ = 0; }
    bool spoken() const { return phase_ == Phase::Live && t_ > 6.5f; }

    Theatre theatre_;
    Tableau next_ = Tableau::Count;                     // what the curtain is falling for
    bool stays_ = false, nextStays_ = false;
    float t_ = 0, alive_ = 0, light_ = 0, said_ = 0, since_ = 0;    // seconds in this phase; how far the picture has woken; the house light; seconds since the words began, and since the curtain rose
    Tableau due_ = Tableau::Count;                      // seen coming, waiting for a quiet moment
    bool dueStays_ = false;
    float quiet_ = 0;                                   // seconds since the player last did something
    uint32_t dueAt_ = 0, dueUntil_ = 0;                 // ticks
    bool longNight_ = false, noSun_ = false;
};

}  // namespace game
