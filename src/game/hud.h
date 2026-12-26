// Interface and orders: reads input, draws the HUD, and turns clicks into sim::Commands.
#pragma once
#include <SDL3/SDL.h>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "engine/ui.h"
#include "game/camera.h"
#include "game/pointer.h"
#include "game/scene.h"
#include "sim/world.h"

namespace game {

class Hud {
public:
    explicit Hud(int player);

    void onEvent(const SDL_Event& e, const sim::World& w, const Scene& scene, Camera& cam);
    void onTick(const sim::World& w);                                       // reads w.events() for messages
    void update(const sim::World& w, const Scene& scene, Camera& cam, float dt);  // scrolling, hover, selection upkeep
    void draw(engine::Ui& ui, const sim::World& w, const Camera& cam);

    std::vector<sim::Command> takeCommands() { return std::exchange(commands_, {}); }
    void answer(const sim::World& w, const sim::Command& c, size_t since);  // right after the order was carried out: who goes and what it cost, or why not. since: the first of w.events() that came of it
    enum class Tap : uint8_t { None, Light, Refused };
    Tap takeTap() { return std::exchange(tap_, Tap::None); }                // something was pressed, and that has to be heard
    bool takeWords() { return std::exchange(spoke_, false); }               // somebody has just begun to say view().words
    const ViewState& view() const { return view_; }
    Pointing pointing(const sim::World& w) const;                           // what a click would do where the mouse is
    void select(std::vector<sim::Id> ids) { view_.selected = std::move(ids); }

    bool paused = false;
    int speed = 1;          // 1, 2 or 4
    int pace() const;       // ... and how fast it really goes: a night all sleep through flies past
    bool quit = false;
    bool sound = true;
    bool scenes = true;                                                     // whether the great moments are shown, see show.h
    bool gentle = false;                                                    // the winters of the next valley, see World
    bool hush = false, onStage = false;                                     // a tableau is on: the last word has to wait for it, or is said in front of it
    enum class Wheel { Guess, Slide, Zoom } wheel = Wheel::Guess;            // what two fingers or a wheel do
    enum class Wish { None, Save, Load, Continue, NewValley, Crossing, Again, Morning };
    Wish takeWish() { return std::exchange(wish_, Wish::None); }            // what the menus asked main for
    size_t morning = 0;                                                     // which one, for Wish::Morning
    std::vector<std::string> mornings;                                      // the saves that can be gone back to, newest first
    void showWall();                                                        // what the tribe remembers
    void showKin(int life = -1);                                            // ... and who it is: everybody who ever lived in it, and one of them told in full
    void showElders();                                                      // what the elders know, before a crossing
    void showTitle(bool canContinue);                                       // the opening screen, over a sleeping valley
    bool onTitle() const;
    bool deciding() const;                                                  // a menu is open, or a place is being chosen
    bool atEnd() const;                                                     // the last word on this game is being said
    glm::vec3 onRock{0, 0, 1};                                              // what is painted on the wall of the cave moves with it: pixels aside and down, and scale
    void note(const sim::World& w, const char* text);
    std::string lastWords() const { return messages_.empty() ? "" : messages_.back().text; }

    // Portraits: who sits for the large one and how many pixels it has, and everybody whose small face is on the screen. See likeness.h.
    struct Sitter { sim::Id who; glm::ivec2 size{0}; };
    Sitter sitter(const sim::World& w, float scale) const;
    std::vector<sim::Id> faces(const sim::World& w) const;
    std::function<int(sim::Id)> faceOf;                                     // where on the sheet a small face lies, below 0 nowhere yet

private:
    struct Button {
        glm::vec2 pos, size;
        int glyph = 0;
        std::string title, body, key;
        sim::Cost cost;
        sim::Deny state = sim::Deny::None;
        float progress = -1;
        sim::Command command;               // sent when pressed ...
        sim::Type place = sim::Type::None;  // ... or a building to put down
        SDL_Keycode hotkey = 0;
        bool wall = false, kin = false, goers = false;      // ... or the paintings to look at, or the families, or who goes to the meeting
        enum class Opens : uint8_t { Nothing, Plans, Digging, Way, Back } opens = Opens::Nothing;     // ... or another set of buttons
    };
    struct Message { std::string text; float age = 0; glm::vec4 color; bool hasPlace = false; glm::vec2 place; uint32_t tick = 0; bool grave = false, reply = false; };

    void say(const sim::World& w, std::string text, glm::vec4 color, const sim::Vec2* at = nullptr, bool grave = false);
    void reply(const sim::World& w, std::string text);                      // to a key that changes something nobody can see; the next reply takes its place
    void touch(glm::vec2 at, glm::vec2 size, bool refused = false);         // this was pressed: it lights up
    void drawTouches(engine::Ui& ui);
    void spend(const sim::World& w, const sim::Cost& c, sim::Id where, int times = 1);   // rises from the place it is paid for; below 0 it comes back
    std::string supper(const sim::World& w);
    void drawWall(engine::Ui& ui, const sim::World& w);
    void drawKin(engine::Ui& ui, const sim::World& w);
    void drawTalk(engine::Ui& ui, const sim::World& w);
    void drawGoers(engine::Ui& ui, const sim::World& w);
    void drawOutcome(engine::Ui& ui, const sim::World& w);
    float drawSeason(engine::Ui& ui, const sim::World& w, float x);
    void askWhoGoes(const sim::World& w);
    void settleWhoGoes(const sim::World& w);                                // whoever is lit goes, however the question was closed
    void layoutButtons(const sim::World& w);
    void press(const sim::World& w, const Button& b);
    void lay(const sim::World& w, glm::vec2 at);                            // puts down what is being placed
    Ghost ghost(const sim::World& w, glm::vec2 at) const;
    void key(const SDL_KeyboardEvent& k, const sim::World& w, const Scene& scene, Camera& cam);
    void steer(const SDL_KeyboardEvent& k, const sim::World& w, const Scene& scene, Camera& cam);   // the keys that stand in for a mouse
    glm::vec2 aim(const sim::World& w, const Scene& scene, const Camera& cam) const;
    glm::vec2 site(const sim::World& w, glm::vec2 at) const;
    void leapTo(const sim::World& w, Camera& cam, bool same);
    void drawKeys(engine::Ui& ui);
    void leftDown(const SDL_MouseButtonEvent& b, const sim::World& w, const Scene& scene, Camera& cam);
    void leftUp(const sim::World& w, const Scene& scene, const Camera& cam);
    void rightDown(const sim::World& w, const Scene& scene, const Camera& cam);
    const sim::Map::Hole* holeAt(const sim::World& w, glm::vec2 at) const;
    sim::Id pick(const sim::World& w, const Scene& scene, const Camera& cam, glm::vec2 at) const;
    void order(sim::Command::Kind kind, std::vector<sim::Id> units, glm::vec2 at = {}, sim::Id target = {});
    std::vector<sim::Id> myPeople(const sim::World& w) const;
    void centreOn(Camera& cam, const sim::World& w, const std::vector<sim::Id>& ids) const;

    void drawTopBar(engine::Ui& ui, const sim::World& w);
    void drawSelection(engine::Ui& ui, const sim::World& w);
    void drawWayRound(engine::Ui& ui, const sim::World& w, const Camera& cam);
    void drawPortrait(engine::Ui& ui, const sim::World& w, const sim::Entity& e);
    bool drawFace(engine::Ui& ui, const sim::World& w, const sim::Entity& e, glm::vec2 at, float size);
    void drawCommands(engine::Ui& ui, const sim::World& w);
    void drawMinimap(engine::Ui& ui, const sim::World& w, const Camera& cam);
    bool robbedLately(const sim::World& w) const;
    void drawTribe(engine::Ui& ui, const sim::World& w);
    void drawWay(engine::Ui& ui, const sim::World& w);
    void drawMessages(engine::Ui& ui, const sim::World& w);
    void drawOverlay(engine::Ui& ui, const sim::World& w);

    int me_;
    ViewState view_;
    std::vector<sim::Command> commands_;
    Wish wish_ = Wish::None;
    std::vector<Button> buttons_;
    std::deque<Message> messages_;
    std::vector<sim::Id> groups_[10];
    glm::vec2 mouse_{0}, dragFrom_{0};
    bool dragging_ = false, attackMove_ = false, torch_ = false;   // choosing where to march, or where to lay the fire
    void speak(const sim::World& w, float dt);                              // the chosen answer
    bool spoke_ = false;
    Tap tap_ = Tap::None;
    struct State;                           // free for hud.cpp to use as it likes
    std::shared_ptr<State> state_;
};

}  // namespace game
