// What the elders say at the beginning. The screen shows it, and the text version prints it, so that whoever tests one tests the other.
#pragma once
#include <string>
#include <vector>
#include "sim/world.h"

namespace game {

inline std::vector<std::string> eldersSay(const sim::World& w) {
    if (w.map().kind == sim::Land::Valley)
        return {w.gentle() ? "Winter comes on the fourth day and stays for two. Lay in wood and food that keeps. While the fire burns, your people live."
                           : "Winter comes on the fourth day and stays for two. It eats wood by the armful, so begin in summer. While the fire burns, your people live.",
                "Whoever dies is gone, and somebody will miss them. The young need a partner from the other fire in this valley: the neighbours can be family, friends or enemies.",
                "There are two ways to win. Go north after a winter, from land to land, until you see the sun come back at the end of the world. Or stay, and be the last fire in the valley.",
                "Many tribes die in their first winter. The last mornings are kept, so you can go back to one of them."};
    const std::string to = sim::bearing(sim::center(w.map().start[1]), sim::center(w.map().start[2]));
    return {"The deer are gone and the bushes are nearly bare. Winter is two days off. The elders speak of a good land to the " + to + ", beyond the mountains.",
            "One way goes over the high pass. It is short, but nothing burns up there and nothing grows, and in the afternoon the storms come. Sleep below it. Leave at first light.",
            "The other goes through the gorge by the water. It is warmer and longer, and others live there: wolves, bears, lions.",
            "Click the hearth to pack up when you are ready. Take what you can carry. Everybody must arrive."};
}

}  // namespace game
