// A saved game on disk: the world, the rival chieftain's memory, and a few bytes for whoever wrote it.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "sim/world.h"

namespace sim {

struct Saved {
    World world;
    Bot::Memory rival;
    std::vector<uint8_t> extra;     // the game keeps the camera and the trodden paths here
    std::string version;            // of the game that wrote it; empty before 0.2.0
};

bool writeSave(const std::filesystem::path& path, const World& w, const Bot::Memory& rival, const std::vector<uint8_t>& extra = {});
std::optional<Saved> readSave(const std::filesystem::path& path);

bool writeFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes);     // aside, and then moved into place: a crash halfway never costs the old one
std::vector<uint8_t> readFile(const std::filesystem::path& path);                         // empty if there is none

}  // namespace sim
