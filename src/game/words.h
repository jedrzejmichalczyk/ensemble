// What the elders say at the beginning. The screen shows it, and the text version prints it, so that whoever tests one tests the other.
#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include "sim/world.h"

namespace game {

// Where the tribes meet, as one speaks of it: "the Tall Stone".
inline std::string placeOf(const sim::World& w) {
    const sim::Entity* mark = w.find(w.meeting().mark);
    return mark ? "the " + std::string(sim::def(mark->type).name) : "the fire between the camps";
}
// "Moss, Reed and Fern"; whoever is not there any more is left out.
inline std::string namesOf(const sim::World& w, const std::vector<sim::Id>& who) {
    std::vector<std::string> all;
    for (const sim::Id id : who) if (const sim::Entity* e = w.find(id)) all.emplace_back(sim::kNames[e->name]);
    std::string text;
    for (size_t i = 0; i < all.size(); ++i) text += (i ? i + 1 == all.size() ? " and " : ", " : "") + all[i];
    return text;
}
// "26 wood, 4 hides": what comes back when something is taken apart; empty if nothing does.
inline std::string backAs(int wood, int stone, const sim::Parts& parts) {
    const std::string all = (wood ? ", " + std::to_string(wood) + " wood" : "") + (stone ? ", " + std::to_string(stone) + " flint" : "") + sim::listed(parts);
    return all.empty() ? all : all.substr(2);
}
// What waits there for somebody without a partner, as far as one knows of the neighbours.
inline std::string chances(const sim::World& w, const sim::Entity& e) {
    if (!w.player(e.owner).met) return "nobody knows who will come";
    const int n = w.suits(e);
    return n ? std::to_string(n) + " there might suit" : "nobody there suits";
}

inline std::vector<std::string> eldersSay(const sim::World& w) {
    if (w.map().kind == sim::Land::Valley)
        return {w.gentle() ? "Winter comes on the fourth day and stays for two. Lay in wood and food that keeps. While the fire burns, your people live."
                           : "Winter comes on the fourth day and stays for two. It eats wood by the armful, so begin in summer. While the fire burns, your people live.",
                "Whoever dies is gone, and somebody will miss them. The young need a partner from the other fire in this valley. In the thaw and in autumn both tribes meet at " + placeOf(w) + ", where they have always met.",
                "There are two ways to win. Go north after a winter, from land to land, until you see the sun come back at the end of the world. Or stay, and be the last fire in the valley.",
                "Many tribes die in their first winter. The last mornings are kept, so you can go back to one of them."};
    const std::string to = sim::bearing(sim::center(w.map().start[1]), sim::center(w.map().start[2]));
    return {"The deer are gone and the bushes are nearly bare. Winter is two days off. The elders speak of a good land to the " + to + ", beyond the mountains.",
            "One way goes over the high pass. It is short, but nothing burns up there and nothing grows, and in the afternoon the storms come. Sleep below it. Leave at first light.",
            "The other goes through the gorge by the water. It is warmer and longer, and others live there: wolves, bears, lions.",
            "Click the hearth to pack up when you are ready. Take what you can carry. Everybody must arrive."};
}

// Who of ours goes to the meeting, or is there. Whoever moved over or found somebody today is not among them any more.
struct Party {
    std::vector<sim::Id> home, way, there;                          // not gone yet, on the way, at the fire
    size_t all() const { return home.size() + way.size() + there.size(); }
};
inline Party partyOf(const sim::World& w, int me) {
    Party p;
    const sim::Meeting& m = w.meeting();
    if (!m.on) {
        if (const int next = w.soonMeeting(); next && m.said[me] == next)
            for (const sim::Id id : m.going) if (const sim::Entity* e = w.find(id); e && e->owner == me) p.home.push_back(id);
        return p;
    }
    for (const sim::Goer& g : m.goers) {
        const sim::Entity* e = w.find(g.who);
        if (!e || g.owner != me || e->owner != me || g.how == sim::Goer::Turned || std::find(m.pairs.begin(), m.pairs.end(), g.who) != m.pairs.end()) continue;
        (w.atMeeting(*e) ? p.there : e->task == sim::Task::Meet ? p.way : p.home).push_back(g.who);
    }
    return p;
}

// What became of everybody who was to go, when the meeting is over: the couples first, then those who found nobody and why, then those who never got there and why.
// Those with the same story are told of together.
struct Outcome {
    enum Kind { Came, Left, Alone, Missed } kind;                   // somebody lives with us now, one of ours lives over there, found nobody, was not there
    std::vector<sim::Id> who;                                       // of a couple first the one whose home it is
    std::string text;
};
inline std::vector<Outcome> outcomeOf(const sim::World& w, int me) {
    using sim::Goer;
    const sim::Meeting& m = w.meeting();
    std::vector<Outcome> all;
    for (size_t i = 0; i + 1 < m.pairs.size(); i += 2) {
        const sim::Entity *host = w.find(m.pairs[i]), *guest = w.find(m.pairs[i + 1]);
        if (!host || !guest) continue;
        const std::string a = sim::kNames[host->name], b = sim::kNames[guest->name];
        if (host->owner == me) all.push_back({Outcome::Came, {host->id, guest->id}, b + " comes to live with " + a + " at our fire."});
        else all.push_back({Outcome::Left, {host->id, guest->id}, b + " goes to live with " + a + " at the neighbours' fire."});
    }
    std::stable_sort(all.begin(), all.end(), [](const Outcome& a, const Outcome& b) { return a.kind < b.kind; });
    const auto lifeOf = [&](const Goer& g) -> const sim::Life& { return w.player(g.owner).lives[static_cast<size_t>(g.life)]; };
    const auto paired = [&](sim::Id id) { return std::find(m.pairs.begin(), m.pairs.end(), id) != m.pairs.end(); };
    std::vector<Goer> theirs;
    for (const Goer& g : m.goers) if (g.owner != me && g.how == Goer::Sat) theirs.push_back(g);
    std::vector<std::pair<std::string, std::vector<Goer>>> told[2];     // why, and whom that goes for: found nobody, was not there
    for (const Goer& g : m.goers) {
        if (g.owner != me || paired(g.who)) continue;
        const sim::Entity* e = w.find(g.who);
        if (!e && g.how == Goer::Sat) continue;                     // that has been told already, and matters more
        std::string why;
        if (g.how == Goer::Sat) {
            int other = 0, fits = 0, free = 0;
            for (const Goer& t : theirs) {
                if (sim::her(lifeOf(t).name) == sim::her(lifeOf(g).name)) continue;
                ++other;
                if (w.related(g.owner, g.life, t.owner, t.life)) continue;
                ++fits, free += !paired(t.who);
            }
            bool asked = false;
            for (const sim::Id id : m.refused) asked |= id == g.who;
            why = theirs.empty() ? "Nobody came from the neighbours." : !other ? sim::her(lifeOf(g).name) ? "Only women came from the neighbours." : "Only men came from the neighbours." : !fits ? "Those who came are close relatives." :
                  asked ? "The answer was no." : !free ? "Whoever might have suited has found somebody else." : "The day was too short to get to know each other.";
        } else if (!e) why = g.how == Goer::Waits ? "Dead before they could set out." : "Died on the way.";
        else if (g.how == Goer::Turned || !w.reachable(e->pos, m.at)) why = "There was no way through.";
        else if (!w.willing(3 - me) && g.how == Goer::Waits) why = "The neighbours did not come: they have not forgotten what was done to them.";
        else if (e->downed()) why = g.how == Goer::Waits ? "Was hurt, and could not go." : "Was struck down on the way.";
        else if (e->sick) why = g.how == Goer::Waits ? "Was ill, and stayed by the fire." : "Fell ill on the way.";
        else if (e->hp * 2 < sim::def(e->type).hp) why = g.how == Goer::Waits ? "Was hurt, and stayed by the fire." : "Was hurt on the way and turned back.";
        else why = g.how == Goer::Waits ? "Was needed at home until it was too late." : "Was held up on the way, and came too late.";
        auto& list = told[g.how == Goer::Sat ? 0 : 1];
        const auto same = std::find_if(list.begin(), list.end(), [&](const auto& t) { return t.first == why; });
        if (same != list.end()) same->second.push_back(g);
        else list.push_back({why, {g}});
    }
    for (int i = 0; i < 2; ++i)
        for (const auto& [why, whom] : told[i]) {
            Outcome o{i ? Outcome::Missed : Outcome::Alone, {}, ""};
            for (size_t k = 0; k < whom.size(); ++k) o.who.push_back(whom[k].who), o.text += (k ? k + 1 == whom.size() ? " and " : ", " : "") + std::string(sim::kNames[lifeOf(whom[k]).name]);
            o.text += (i ? whom.size() == 1 ? " was not there. " : " were not there. " : whom.size() == 1 ? " has found nobody. " : " have found nobody. ") + why;
            all.push_back(std::move(o));
        }
    return all;
}
// "One couple has found each other": the heading over all that.
inline std::string outcomeTitle(const std::vector<Outcome>& all) {
    const auto couples = std::count_if(all.begin(), all.end(), [](const Outcome& o) { return o.kind == Outcome::Came || o.kind == Outcome::Left; });
    const bool there = std::any_of(all.begin(), all.end(), [](const Outcome& o) { return o.kind != Outcome::Missed; });
    return couples == 1 ? "A couple has found each other" : couples == 2 ? "Two couples have found each other" : couples ? "Three couples have found each other" : there ? "Nobody has found anybody" : "None of ours was there";
}

// Before the tribe goes further north: what fits, what there is, and what the first evening asks for.
inline std::string whatFits(const sim::World& w, int me) {
    const int room = w.packRoom(me), have = w.burden(me);
    return std::to_string(w.player(me).bearers) + " grown people carry about " + std::to_string(room) + (have > room ? " of the " + std::to_string(have) + " that we own" : ", and we own " + std::to_string(have)) +
           " (dried food, nuts and fat count half). We arrive tomorrow at daybreak. The first hearth takes up to " + std::to_string(sim::kFirstFire) + " wood, no flint.";
}

}  // namespace game
