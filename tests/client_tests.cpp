// What the player sees and hears, as far as numbers can tell: no window, no graphics card.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include "game/figure.h"
#include "game/hud.h"
#include "game/likeness.h"
#include "game/models.h"
#include "game/show.h"
#include "game/words.h"
#include "sim/world.h"

using namespace game;
using sim::World, sim::Bot, sim::Entity, sim::Command, sim::Type, sim::Id, sim::Event;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static Entity* first(const World& w, Type t, int owner) {
    for (const Entity& e : w.entities()) if (e.type == t && e.owner == owner) return const_cast<Entity*>(&e);
    return nullptr;
}

// Whoever sits for a portrait sits still, wherever they walk meanwhile; and the small faces neither jerk nor go without a picture.
static void portraitsSitStill() {
    World w(3);
    Bot a(1), b(2);
    const auto step = [&] { a.think(w), b.think(w), w.tick(), w.clearEvents(); };
    for (int i = 0; i < 1500; ++i) step();
    const Models models = buildModels(Fine::None);
    Scene scene(w, models);
    std::vector<Id> all;
    for (const Entity& e : w.entities()) if (e.owner == 1 && sim::isHuman(e.type)) all.push_back(e.id);
    std::vector<std::unique_ptr<Likeness>> large;
    for (size_t i = 0; i < all.size(); ++i) large.push_back(std::make_unique<Likeness>(models));
    Likeness small(models);
    std::map<uint32_t, glm::vec2> was, before, face;
    std::map<uint32_t, int> painted;
    Camera cam;
    cam.screen = {1600, 900};
    ViewState view;
    DrawList list;
    const glm::ivec2 size(188, 206);
    int walking = 0, n = 0;
    float jerk = 0, leap = 0;
    double owed = 0;
    const auto on = [](const Sitting& s, glm::vec3 p, glm::vec2 wide) { const glm::vec4 q = s.picture.frame.viewProj * glm::vec4(p, 1); return glm::vec2(q.x / q.w * 0.5f + 0.5f, 0.5f - q.y / q.w * 0.5f) * wide; };
    for (int f = 0; f < 240; ++f) {
        for (owed += 1 / 60.0; owed >= 0.05; owed -= 0.05) step();
        const float alpha = static_cast<float>(owed / 0.05);
        scene.build(w, cam, view, alpha, 1 / 60.0f, list);
        for (size_t i = 0; i < all.size(); ++i) {
            const Entity* e = w.find(all[i]);
            if (!e) continue;
            large[i]->paint(w, scene, list, view, all[i], size, {}, alpha, 1 / 60.0f);
            for (const Sitting& s : large[i]->sittings()) {
                if (s.cell >= 0 || s.picture.people.empty()) continue;
                const glm::vec2 head = on(s, moved(s.picture.people.front(), Head, {0, 0.932f, 0.022f}), size);
                if (was.contains(e->id.v) && f > 30) {
                    const glm::vec2 v = head - was[e->id.v];
                    jerk = std::max(jerk, glm::length(v - before[e->id.v])), before[e->id.v] = v;
                    walking += !(e->pos == e->prev), ++n;
                    CHECK(head.x > 30 && head.x < 158 && head.y > 10 && head.y < 170);
                }
                was[e->id.v] = head;
            }
        }
        small.paint(w, scene, list, view, {}, {}, all, alpha, 1 / 60.0f);
        for (const Sitting& s : small.sittings())
            for (const Id id : all) if (small.faceOf(id) == s.cell && !s.picture.people.empty()) {
                const glm::vec2 brow = on(s, moved(s.picture.people.front(), Head, {0.05f, 1.02f, 0.06f}), glm::vec2(128));
                if (face.contains(id.v)) leap = std::max(leap, glm::length(brow - face[id.v]));
                face[id.v] = brow, ++painted[id.v];
            }
    }
    std::printf("  %d pictures, %d of people on their way: the head never jerks by more than %.2f pixels, a small face never leaps by more than %.2f\n", n, walking, static_cast<double>(jerk), static_cast<double>(leap));
    CHECK(walking > 100 && jerk < 1.5f && leap < 1.5f);
    for (const Id id : all) CHECK(painted[id.v] > 5);
}

// A picture of a great moment waits until the player has their hands free, and no click takes it away before there is anything to be seen: or else the
// game would only go black for two seconds, and nobody would know why.
static void nobodySitsInTheDark() {
    World w(3);
    Bot a(1), b(2);
    for (int i = 0; i < 200; ++i) a.think(w), b.think(w), w.tick(), w.clearEvents();
    const Models models = buildModels(Fine::None);
    const auto met = [&](Show& show) {
        const_cast<std::vector<Event>&>(w.events()).push_back({.kind = Event::Strangers, .player = 1});
        show.onEvents(w, 1);
        w.clearEvents();
    };
    const auto frame = [&](Show& show) { show.consider(w, 1, false), show.advance(1 / 60.0f); };
    {
        Show show(models);                                          // somebody who clicks twice a second: nothing gets in their way
        met(show);
        for (int f = 0; f < 600; ++f) { if (f % 30 == 0) show.busy(); frame(show); CHECK(!show.on()); }
        int waited = 0;                                             // ... and when they look up, there it is
        while (!show.on() && waited < 600) frame(show), ++waited;
        CHECK(waited > 60 && waited < 150);
        int dark = 0, lit = 0;                                      // the next click comes at once: it does not count yet
        for (int f = 0; f < 240 && show.on(); ++f) {
            if (f % 12 == 0) show.busy(), show.skip();
            frame(show);
            const float light = show.covers() ? show.light() : show.house();
            dark += light < 0.25f, lit += show.covers() && light > 0.8f;
        }
        std::printf("  clicked away at once: %d frames nearly dark, %d frames of the picture\n", dark, lit);
        CHECK(!show.on() && lit > 0 && dark < 60);
    }
    {
        Show show(models);                                          // with a menu open nothing begins
        met(show);
        for (int f = 0; f < 300; ++f) show.consider(w, 1, true), show.advance(1 / 60.0f);
        CHECK(!show.on());
    }
}

// Every button that can be pressed answers at once: something is to be heard, and there is a line that says what will happen or why it cannot.
static void everyButtonAnswers() {
    World w(3);
    Bot a(1), b(2);
    for (int i = 0; i < 400; ++i) a.think(w), b.think(w), w.tick(), w.clearEvents();
    sim::Player& us = const_cast<sim::Player&>(w.player(1));
    const Models models = buildModels(Fine::None);
    Scene scene(w, models);
    Camera cam;
    cam.screen = {1600, 900};
    Hud hud(1);
    hud.scenes = false;
    const auto press = [&](SDL_Keycode k) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN, e.key.key = k, e.key.down = true;
        hud.onEvent(e, w, scene, cam);
    };
    const auto obey = [&] {
        bool refused = false;
        for (const Command& c : hud.takeCommands()) {
            const size_t since = w.events().size();
            w.apply(c);
            hud.answer(w, c, since);
            for (size_t i = since; i < w.events().size(); ++i) refused |= w.events()[i].kind == Event::Denied;
        }
        return refused;
    };
    const auto quiet = [&] { hud.update(w, scene, cam, 8.0f), hud.takeTap(), hud.takeCommands(), hud.takeWords(); };      // whatever was said is over
    // The gift of the owner: 60 food, and nothing on the screen until somebody had walked through half the valley. Here not a tick passes.
    us.food = us.berries = 400, us.wood = us.stone = 900, us.beads = 3, us.met = true, us.parts = {60, 60, 60, 60, 60};
    const Id hearth = first(w, Type::Hearth, 1)->id;
    hud.select({hearth});
    for (const auto& [key, what] : {std::pair{SDLK_I, "60 food"}, {SDLK_U, "furs"}, {SDLK_Z, "strand of beads"}, {SDLK_C, "child"}}) {
        quiet();
        press(key);
        const bool heard = hud.takeTap() != Hud::Tap::None;
        const bool refused = obey();
        std::printf("  %c: %s\n", static_cast<int>(key), hud.lastWords().c_str());
        CHECK(heard && !hud.lastWords().empty());
        CHECK(refused || hud.lastWords().find(what) != std::string::npos);
    }
    CHECK(std::any_of(w.entities().begin(), w.entities().end(), [](const Entity& e) { return e.owner == 1 && e.task == sim::Task::Visit; }));

    // And now everything there is, whoever or whatever is chosen, rich and poor.
    int pressed = 0, silent = 0;
    for (const bool rich : {true, false}) {
        if (!rich) us.food = us.berries = us.roots = us.nuts = us.dried = us.raw = us.wood = us.stone = us.beads = 0, us.parts = {};
        std::vector<Id> all;
        for (const Entity& e : w.entities()) if (e.owner == 1 && e.type != Type::None && !e.within) all.push_back(e.id);
        for (const Id id : all)
            for (SDL_Keycode k = SDLK_A; k <= SDLK_Z; ++k) {
                if (!w.find(id)) break;
                if (k == SDLK_M || k == SDLK_P || k == SDLK_Y || k == SDLK_N || k == SDLK_V || k == SDLK_Q || k == SDLK_W || k == SDLK_E || k == SDLK_H) continue;     // these belong to no button, or to one that opens something
                press(SDLK_ESCAPE), hud.paused = false;
                Hud fresh(1);                                       // nothing open, nothing said
                fresh.select({id});
                std::swap(hud, fresh);
                press(k);
                const Hud::Tap tap = hud.takeTap();
                const std::vector<Command> orders = hud.takeCommands();
                if (tap == Hud::Tap::None && orders.empty()) continue;      // no such button here
                ++pressed;
                CHECK(tap != Hud::Tap::None);
                for (const Command& c : orders) { const size_t since = w.events().size(); w.apply(c), hud.answer(w, c, since); }
                if ((tap == Hud::Tap::Refused || !orders.empty()) && hud.lastWords().empty()) ++silent, std::printf("  nothing is said: %c on a %s\n", static_cast<int>(k), sim::def(w.find(id)->type).name);
                w.clearEvents();
            }
    }
    std::printf("  %d buttons pressed, %d without a word\n", pressed, silent);
    CHECK(pressed > 60 && silent == 0);
}

// Whoever is lit when the question about the meeting is closed does go, also when it is closed with Escape; until the evening it can be seen at the top who
// goes; and when it is over it is told what became of every one of them.
static void theMeetingIsTold() {
    int sent = 0, told = 0, ends = 0;
    for (const uint64_t seed : {1u, 4u, 7u}) {
        World w(seed);
        Bot a(1), b(2);
        a.mingles = false;                                          // that is up to the player
        const Models models = buildModels(Fine::None);
        Scene scene(w, models);
        Camera cam;
        cam.screen = {1600, 900};
        Hud hud(1);
        hud.scenes = false;
        const auto escape = [&] {
            SDL_Event e{};
            e.type = SDL_EVENT_KEY_DOWN, e.key.key = SDLK_ESCAPE, e.key.down = true;
            hud.onEvent(e, w, scene, cam);
            for (const Command& c : hud.takeCommands()) { const size_t since = w.events().size(); w.apply(c), hud.answer(w, c, since); }
        };
        std::vector<Id> going;
        int about = 0;
        for (int i = 0; i < 6 * sim::kDayTicks; ++i) {
            w.clearEvents(), a.think(w), b.think(w), w.tick();
            const bool over = std::any_of(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == Event::Parted && e.player == 1; });
            hud.onTick(w);
            if (hud.paused && w.soonMeeting() && !w.meeting().on && about != w.soonMeeting()) {
                about = w.soonMeeting();
                escape();
                going = w.meeting().going;
                sent += !going.empty();
                CHECK(!hud.paused && w.meeting().said[1] == about && partyOf(w, 1).all() == going.size() && !hud.lastWords().empty());
                CHECK(!going.empty() || std::none_of(w.entities().begin(), w.entities().end(), [&](const Entity& e) { return e.owner == 1 && w.suits(e) && !e.sick && sim::isHuman(e.type) && std::count(w.unmarried(1).begin(), w.unmarried(1).end(), e.id); }));
            } else if (hud.paused && !over) escape();
            if (!over || going.empty()) continue;
            ++ends;
            const std::vector<Outcome> all = outcomeOf(w, 1);
            std::string text;
            for (const Outcome& o : all) text += " " + o.text, told += static_cast<int>(o.who.size());
            std::printf("  day %d: %s.%s\n", w.day(), outcomeTitle(all).c_str(), text.c_str());
            for (int k = 0; k < 1300 && !hud.deciding() && w.day() == about; ++k) w.clearEvents(), w.tick(), hud.onTick(w);      // after bad news it waits a little
            if (!all.empty() && !hud.deciding()) std::printf("  nothing is shown: now %u, day %d, at %d, alive %d %d, ends %d\n", w.now(), w.day(), w.dayTick(), w.player(1).alive, w.player(2).alive, hud.atEnd());
            CHECK(all.empty() || hud.deciding());
            if (hud.paused) escape();                               // nothing is shown when whoever was chosen has been given other work: that was told at once
            CHECK(!hud.paused);
            going.clear();
        }
    }
    CHECK(sent >= 4 && ends >= 4 && told >= 6);
}

int main(int argc, char** argv) {
    const std::vector<std::pair<std::string, std::function<void()>>> tests = {{"portraits", portraitsSitStill}, {"dark", nobodySitsInTheDark}, {"answers", everyButtonAnswers}, {"meeting", theMeetingIsTold}};
    for (const auto& [name, fn] : tests) {
        if (argc > 1 && argv[1] != name) continue;
        std::printf("%s\n", name.c_str());
        fn();
    }
    std::printf(failures ? "%d check(s) failed\n" : "all good\n", failures);
    return failures ? 1 : 0;
}
