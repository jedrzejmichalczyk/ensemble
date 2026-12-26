// A match on record: how the world was, and every order since. Played back it gives the same match again,
// tick for tick, which is how a mistake seen once can be looked at as often as needed.
// Unlike a saved game it only fits the rules it was made with. So it knows them, and whoever plays it back has to ask `mine`.
#pragma once
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "sim/world.h"

namespace sim {

struct Journal {
    static constexpr uint32_t kEvery = 200;                 // ticks between two fingerprints
    struct Order { uint32_t tick = 0; Command command; };   // given after this tick, before the next
    struct Mark { uint32_t tick = 0; uint64_t sum = 0; };
    std::string version, rules;                             // of the game that recorded it
    std::vector<uint8_t> start;                             // a saved world
    std::vector<Order> orders;
    std::vector<Mark> marks;

    explicit Journal(const World& w);
    Journal() = default;
    bool mine() const;                                      // recorded with the rules of this game: it has to come out the same

    void upTo(const World& w);                              // the record goes as far as this. Say so before writing, or it ends with the last order
    bool write(const std::filesystem::path& path) const;
    static std::optional<Journal> read(const std::filesystem::path& path);

    struct Replay {
        std::optional<World> world;                         // as it was at the end; empty if the start cannot be read
        uint32_t strayed = 0;                               // the first fingerprint that did not match, 0 if all did
    };
    using Watch = std::function<void(const World&)>;        // called after every tick, with what has just happened still in events()
    Replay replay(uint32_t until = UINT32_MAX, const Watch& watch = {}) const;       // up to this tick, or as far as the record goes
};

}  // namespace sim
