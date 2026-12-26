// The game over a pipe: a program sends the same orders that a person would type, a line at a time, and gets a line of JSON back.
//
//   new 7 until 9          a fresh valley; words as for `playtest new`
//   gather Ash berries; wait 30        any orders. Answer: the time, what was heard, whether it is over
//   look                   everything this tribe knows, for a program to read
//   costs                  what everything costs, once
//   facts [6]              what has happened so far, in numbers (facts.h); or until the end of day 6, if it was asked for: new 7 until 9 note 6
//   save FILE              so that one can look at it: ensemble --load FILE
//   record FILE            the whole match, for `playtest replay` and `playtest facts`
//
// lab/ensemble.py speaks this, so nobody has to write it by hand.
#pragma once
#include <iostream>
#include "sim/savefile.h"
#include "text.h"

namespace text {

inline const char* wordOf(Type t) {
    for (const Named& n : kThings) if (n.type == t) return n.word;
    return isHuman(t) ? (t == Type::Hunter ? "hunter" : "gatherer") : "";
}

inline Json& place(Json& j, const char* key, Vec2 at) { return j.key(key).open('[').value(at.x.floor()).value(at.y.floor()).close(']'); }

inline std::string costs() {
    Json j;
    const auto one = [&](const char* word, int ticks, const Cost& c) {
        if (!*word) return;
        const std::pair<const char*, int> parts[] = {{"food", c.food}, {"wood", c.wood}, {"flint", c.stone}, {"hides", c.parts.hide}, {"furs", c.parts.fur}, {"bones", c.parts.bone}, {"ivory", c.parts.ivory}, {"fat", c.parts.fat}};
        j.key(word).open('{').add("seconds", ticks / kTicksPerSecond);
        for (const auto& [what, n] : parts) if (n) j.add(what, n);
        j.close('}');
    };
    j.open('{');
    for (size_t t = 1; t < static_cast<size_t>(Type::Count); ++t) if (isBuilding(static_cast<Type>(t)) && def(static_cast<Type>(t)).makeTicks) one(wordOf(static_cast<Type>(t)), def(static_cast<Type>(t)).makeTicks, def(static_cast<Type>(t)).cost);
    one("child", def(Type::Gatherer).makeTicks, def(Type::Gatherer).cost);
    one("hunter", def(Type::Hunter).makeTicks, def(Type::Hunter).cost);
    for (size_t t = 0; t < std::size(kTechWords); ++t) one(kTechWords[t], def(static_cast<Tech>(t)).ticks, def(static_cast<Tech>(t)).cost);
    return j.close('}').s;
}

inline std::string look(const Game& g) {
    const World& w = g.w;
    const Player &p = w.player(kMe);
    Json j;
    j.open('{').add("day", w.day()).add("minute", static_cast<int>(int64_t{w.dayTick()} * 1440 / kDayTicks)).add("season", seasonName(w.season())).add("night", w.night()).add("temperature", w.temperature(g.home()));
    j.add("winter_days", w.winterDays()).add("burns", w.burns(kMe)).add("meal", w.mealFor(kMe)).add("people", p.pop).add("beds", p.popCap);
    const std::pair<const char*, int> stock[] = {{"food", p.eats()}, {"cooked", p.food}, {"berries", p.berries}, {"roots", p.roots}, {"nuts", p.nuts}, {"dried", p.dried}, {"fat", p.parts.fat}, {"raw", p.raw}, {"wood", p.wood}, {"flint", p.stone},
                                                  {"hides", p.parts.hide}, {"furs", p.parts.fur}, {"bones", p.parts.bone}, {"ivory", p.parts.ivory}, {"beads", p.beads}};
    j.key("stock").open('{');
    for (const auto& [what, n] : stock) j.add(what, n);
    j.close('}').add("owed", p.owed).add("grief", p.grief / kTicksPerSecond).add("regard", w.player(2).regard).add("friends", w.player(2).friends).add("met", p.met);
    place(j, "home", g.home());
    if (p.met) place(j, "rivals", w.homeOf(2));
    j.key("knows").open('[');
    for (size_t t = 0; t < p.tech.size(); ++t) if (p.tech[t]) j.value(kTechWords[t]);
    j.close(']').key("tribe").open('[');
    for (const Entity& e : w.entities()) {
        if (e.type == Type::None || e.owner != kMe || !isHuman(e.type)) continue;
        j.open('{').add("id", e.id.v).add("name", kNames[e.name]).add("is", w.child(e) ? "child" : wordOf(e.type)).add("old", e.old).add("does", taskName(e.task)).add("hp", e.hp).add("full", def(e.type).hp).add("warm", e.warmth / 10).add("sick", e.sick > 0).add("down", e.downed()).add("carries", e.cargo);
        if (const Entity* t = w.find(e.target)) j.add("target", t->id.v);
        place(j, "at", e.pos).close('}');
    }
    j.close(']').key("camp").open('[');
    for (const Entity& e : w.entities()) {
        if (e.type == Type::None || e.owner != kMe || !isBuilding(e.type)) continue;
        j.open('{').add("id", e.id.v).add("is", wordOf(e.type)).add("built", e.built()).add("hp", e.hp).add("full", def(e.type).hp).add("lit", e.lit()).add("fuel", e.fuel).add("busy", e.queue.size());
        place(j, "at", e.pos).close('}');
    }
    j.close(']').key("seen").open('[');
    for (const Entity& e : w.entities()) {
        if (e.owner == kMe || !knows(w, e)) continue;
        j.open('{').add("id", e.id.v).add("is", e.type == Type::Grave ? "grave" : wordOf(e.type)).add("far", distance(e.pos, g.home()).floor());
        if (e.owner) j.add("rival", true);
        if (isResource(e.type)) j.add("left", e.amount);
        else if (def(e.type).hp) j.add("hp", e.hp);
        if (isAnimal(e.type) && (e.task == Task::Attack || e.task == Task::Menace)) j.add("threatens", true);
        place(j, "at", e.pos).close('}');
    }
    return j.close(']').close('}').s;
}

inline std::string heard(Game& g) {
    Json j;
    j.open('{').add("day", g.w.day()).add("minute", static_cast<int>(int64_t{g.w.dayTick()} * 1440 / kDayTicks)).add("over", g.over()).add("alive", g.w.player(kMe).alive).add("won", !g.w.player(2).alive).add("cut", g.dropped);
    j.key("news").open('[');
    std::stringstream in(g.news);
    for (std::string line; std::getline(in, line);) if (const size_t at = line.find_first_not_of(' '); at != std::string::npos) j.value(line.substr(at));
    g.news.clear();
    g.income.clear();
    return j.close(']').close('}').s;
}

template <class Begin> int serve(Begin&& begin) {        // begin(words) makes a new Game
    std::optional<Game> g;
    std::optional<Journal> journal;
    for (std::string line; std::getline(std::cin, line);) {
        std::stringstream in(line);
        std::string verb, file;
        in >> verb;
        std::string out;
        if (verb == "quit") break;
        if (verb == "new") {
            std::vector<std::string> words;
            for (std::string s; in >> s;) words.push_back(s);
            g.reset();
            g.emplace(begin(words));
            journal.emplace(g->w);
            g->journal = &*journal;
            g->w.record(&*journal);
            out = heard(*g);
        } else if (verb == "costs") out = costs();
        else if (!g) out = R"({"error":"new SEED first"})";
        else if (verb == "look") out = look(*g);
        else if (int day = 0; verb == "facts" && in >> day) out = g->asOf.contains(day) && !g->asOf[day].empty() ? g->asOf[day] : g->facts.json(g->w);
        else if (verb == "facts") out = g->facts.json(g->w);
        else if (verb == "save" || verb == "record") {
            in >> std::ws;
            std::getline(in, file);
            Json j;
            journal->upTo(g->w);
            out = j.open('{').add("written", verb == "save" ? writeSave(file, g->w, g->rival.memory()) : journal->write(file)).close('}').s;
        } else {
            g->dropped = false;
            g->orders(line);
            out = heard(*g);
        }
        std::cout << out << std::endl;
    }
    return 0;
}

}  // namespace text
