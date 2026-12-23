// A saved game on disk: the world, the rival chieftain's memory, and a few bytes for whoever wrote it.
#pragma once
#include <filesystem>
#include <fstream>
#include <iterator>
#include "sim/world.h"

namespace sim {

struct Saved {
    World world;
    uint32_t rival = 0;
    std::vector<uint8_t> extra;     // the game keeps the camera and the trodden paths here
};

inline bool writeSave(const std::filesystem::path& path, const World& w, uint32_t rival, const std::vector<uint8_t>& extra = {}) {
    std::vector<uint8_t> out;
    auto number = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i))); };
    number(rival);
    number(static_cast<uint32_t>(extra.size()));
    out.insert(out.end(), extra.begin(), extra.end());
    const std::vector<uint8_t> world = w.save();
    out.insert(out.end(), world.begin(), world.end());
    // Written aside and moved into place, so a crash halfway never costs the old save.
    std::filesystem::path aside = path;
    aside += ".part";
    {
        std::ofstream f(aside, std::ios::binary);
        f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
        if (!f.flush()) return false;
    }
    std::error_code error;
    std::filesystem::rename(aside, path, error);
    return !error;
}

inline std::optional<Saved> readSave(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    const std::vector<uint8_t> in{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    if (in.size() < 8) return {};
    auto number = [&](size_t at) { return uint32_t{in[at]} | uint32_t{in[at + 1]} << 8 | uint32_t{in[at + 2]} << 16 | uint32_t{in[at + 3]} << 24; };
    const size_t extra = number(4);
    if (extra > in.size() - 8) return {};
    std::optional<World> w = World::load(std::span(in).subspan(8 + extra));
    if (!w) return {};
    const auto from = in.begin() + 8;
    return Saved{std::move(*w), number(0), {from, from + static_cast<std::ptrdiff_t>(extra)}};
}

}  // namespace sim
