#include "sim/journal.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include "sim/archive.h"

namespace sim {
namespace {
constexpr uint32_t kMagic = 0x4E534E45;  // "ENSN"
}

template <class A> void io(A& a, Command& c) { all(a, c.kind, c.player, c.units, c.target, c.at, c.type, c.tech, c.to); }
template <class A> void io(A& a, Journal::Order& o) { all(a, o.tick, o.command); }
template <class A> void io(A& a, Journal::Mark& m) { all(a, m.tick, m.sum); }

bool Journal::write(const std::filesystem::path& path) const {
    Writer w;
    uint32_t magic = kMagic;
    Journal& me = const_cast<Journal&>(*this);  // a Writer only looks
    all(w, magic, me.start, me.orders, me.marks);
    std::filesystem::path aside = path;
    aside += ".part";
    {
        std::ofstream f(aside, std::ios::binary);
        f.write(reinterpret_cast<const char*>(w.bytes.data()), static_cast<std::streamsize>(w.bytes.size()));
        if (!f.flush()) return false;
    }
    std::error_code error;
    std::filesystem::rename(aside, path, error);
    return !error;
}

std::optional<Journal> Journal::read(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    const std::vector<uint8_t> in{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    Reader r{in};
    uint32_t magic = 0;
    Journal j;
    all(r, magic, j.start, j.orders, j.marks);
    if (!r.ok || magic != kMagic) return {};
    return j;
}

Journal::Replay Journal::replay(uint32_t until) const {
    Replay out{World::load(start)};
    if (!out.world) return out;
    World& w = *out.world;
    const uint32_t end = std::min(until, std::max(orders.empty() ? 0 : orders.back().tick + 1, marks.empty() ? 0 : marks.back().tick));
    size_t order = 0, mark = 0;
    while (w.now() < end) {
        for (; order < orders.size() && orders[order].tick <= w.now(); ++order) w.apply(orders[order].command);
        w.tick();
        w.clearEvents();
        while (mark < marks.size() && marks[mark].tick < w.now()) ++mark;
        if (mark < marks.size() && marks[mark].tick == w.now() && marks[mark].sum != w.checksum() && !out.strayed) out.strayed = w.now();
    }
    return out;
}

}  // namespace sim
