// What the elders say at the beginning. The screen shows it, and the text version prints it, so that whoever tests one tests the other.
#pragma once
#include <string>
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

// Why nobody has found anybody at the meeting that is over: whoever sat there for a day wants to know. Empty if there is nothing to say.
inline std::string whyNobody(const sim::World& w, int me) {
    int ours[2] = {}, theirs[2] = {};
    bool suited = false;                                            // two of them could have: whoever sits there together finds each other
    std::vector<const sim::Entity*> us, them;
    for (const sim::Id id : w.meeting().guests)
        if (const sim::Entity* e = w.find(id); e && sim::isHuman(e->type)) ++(e->owner == me ? ours : theirs)[sim::her(e->name)], (e->owner == me ? us : them).push_back(e);
    if (them.empty()) return "Nobody came from the neighbours.";
    for (int she = 0; she < 2; ++she) if (!ours[!she] && !theirs[!she]) return she ? "There were only young women at the fire." : "There were only young men at the fire.";
    for (const sim::Entity* a : us) for (const sim::Entity* b : them) suited |= sim::her(a->name) != sim::her(b->name) && !w.related(a->owner, a->life, b->owner, b->life);
    return !w.meeting().refused.empty() ? "" : suited ? "Those who might have suited never sat at the fire together." : "They are all too closely related.";
}

// Before the tribe goes further north: what fits, what there is, and what the first evening asks for.
inline std::string whatFits(const sim::World& w, int me) {
    const int room = w.packRoom(me), have = w.burden(me);
    return std::to_string(w.player(me).bearers) + " grown people carry about " + std::to_string(room) + (have > room ? " of the " + std::to_string(have) + " that we own" : ", and we own " + std::to_string(have)) +
           " (dried food, nuts and fat count half). We arrive tomorrow at daybreak. The first hearth takes up to " + std::to_string(sim::kFirstFire) + " wood, no flint.";
}

}  // namespace game
