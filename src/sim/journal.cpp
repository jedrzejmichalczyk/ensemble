#include "sim/journal.h"
#include <algorithm>
#include "sim/archive.h"
#include "sim/savefile.h"
#include "sim/version.h"

namespace sim {
namespace {
constexpr uint32_t kMagic = 0x52534E45;  // "ENSR"
}

template <class A> void io(A& a, Command& c) { SAVED(a, c, c.kind, c.player, c.units, c.target, c.at, c.type, c.tech, c.to); }
template <class A> void io(A& a, Journal::Order& o) { SAVED(a, o, o.tick, o.command); }
template <class A> void io(A& a, Journal::Mark& m) { SAVED(a, m, m.tick, m.sum); }
template <class A> void io(A& a, Journal& j) { SAVED(a, j, j.version, j.rules, j.start, j.orders, j.marks); }

Journal::Journal(const World& w) : version(kVersion), rules(kRules), start(w.save()) {}
bool Journal::mine() const { return rules == kRules; }

void Journal::upTo(const World& w) {
    if (!orders.empty() && orders.back().tick >= w.now()) return;   // given, but no time has passed since: it goes one tick further than this already
    if (marks.empty() || marks.back().tick < w.now()) marks.push_back({w.now(), w.checksum()});
}

bool Journal::write(const std::filesystem::path& path) const {
    Writer w;
    io(w, const_cast<Journal&>(*this));  // a Writer only looks
    return writeFile(path, sealed(kMagic, w));
}

std::optional<Journal> Journal::read(const std::filesystem::path& path) {
    const std::vector<uint8_t> in = readFile(path);
    const std::optional<Opened> file = opened(kMagic, in);
    if (!file) return {};
    Reader r(file->rest, file->shapes);
    Journal j;
    r.begin(j);
    if (!r.atEnd()) return {};
    return j;
}

Journal::Replay Journal::replay(uint32_t until, const Watch& watch) const {
    Replay out{World::load(start)};
    if (!out.world) return out;
    World& w = *out.world;
    const uint32_t end = std::min(until, std::max(orders.empty() ? 0 : orders.back().tick + 1, marks.empty() ? 0 : marks.back().tick));
    size_t order = 0, mark = 0;
    while (w.now() < end) {
        for (; order < orders.size() && orders[order].tick <= w.now(); ++order) w.apply(orders[order].command);
        w.tick();
        if (watch) watch(w);
        w.clearEvents();
        while (mark < marks.size() && marks[mark].tick < w.now()) ++mark;
        if (mark < marks.size() && marks[mark].tick == w.now() && marks[mark].sum != w.checksum() && !out.strayed) out.strayed = w.now();
    }
    return out;
}

}  // namespace sim
