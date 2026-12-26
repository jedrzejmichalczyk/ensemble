#include "sim/savefile.h"
#include <fstream>
#include <iterator>
#include "sim/archive.h"
#include "sim/version.h"

namespace sim {
namespace {
constexpr uint32_t kMagic = 0x47534E45;  // "ENSG"
}

struct Envelope {
    std::string version;
    Bot::Memory rival;
    std::vector<uint8_t> extra, world;
};

template <class A> void io(A& a, Bot::Memory& m) { SAVED(a, m, m.since, m.raids, m.stage, m.place); }
template <class A> void io(A& a, Envelope& e) { SAVED(a, e, e.version, e.rival, e.extra, e.world); }

bool writeFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::filesystem::path aside = path;
    aside += ".part";
    {
        std::ofstream f(aside, std::ios::binary);
        f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!f.flush()) return false;
    }
    std::error_code error;
    std::filesystem::rename(aside, path, error);
    return !error;
}

std::vector<uint8_t> readFile(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

bool writeSave(const std::filesystem::path& path, const World& w, const Bot::Memory& rival, const std::vector<uint8_t>& extra) {
    Envelope e{kVersion, rival, extra, w.save()};
    Writer out;
    io(out, e);
    return writeFile(path, sealed(kMagic, out));
}

std::optional<Saved> readSave(const std::filesystem::path& path) {
    const std::vector<uint8_t> in = readFile(path);
    Envelope e;
    if (const std::optional<Opened> file = opened(kMagic, in)) {
        Reader r(file->rest, file->shapes);
        r.begin(e);
        if (!r.atEnd()) return {};
    } else {                                            // before things had names: four numbers, how many extra bytes, those, and the world
        if (in.size() < 20) return {};
        const auto number = [&](size_t at) { return uint32_t{in[at]} | uint32_t{in[at + 1]} << 8 | uint32_t{in[at + 2]} << 16 | uint32_t{in[at + 3]} << 24; };
        const size_t extra = number(16);
        if (extra > in.size() - 20) return {};
        const auto from = in.begin() + 20, mid = from + static_cast<std::ptrdiff_t>(extra);
        e = {"", {number(0), number(4), number(8), number(12)}, {from, mid}, {mid, in.end()}};
    }
    std::optional<World> w = World::load(e.world);
    if (!w) return {};
    return Saved{std::move(*w), e.rival, std::move(e.extra), std::move(e.version)};
}

}  // namespace sim
