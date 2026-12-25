// A whole land in one picture, seen from above and turned as the game shows it. For judging land that is made by rule:
// is it varied, can one walk through, where do things live?
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include "picture.h"
#include "sim/savefile.h"

using namespace sim;

namespace {

const char* kHelp = R"(Ensemble atlas

  atlas valley SEED out.png [COLUMNS]     a fresh land from above; with COLUMNS a sheet of that many squared, from SEED on
  atlas crossing SEED out.png [COLUMNS]
  atlas GAME out.png                      a saved game as it stands now

Red: ways people are meant to find. Dark: too steep to walk. White: snow. Dots: people yellow, beasts red, deer orange,
mammoths brown, berries magenta, flint grey, fish pale blue, caves black, fires bright.
)";

void draw(const World& w, Picture& p, int ox, int oy, int size) {
    const Map& m = w.map();
    const float k = static_cast<float>(size) / (2.0f * Map::N);
    auto spot = [&](Vec2 v) {
        const float x = v.x.toFloat(), y = v.y.toFloat();
        return std::pair{static_cast<float>(ox) + (x - y + Map::N) * k, static_cast<float>(oy) + (x + y) * k};
    };
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            const float s = static_cast<float>(i) / k - Map::N, t = static_cast<float>(j) / k, x = (s + t) / 2, y = (t - s) / 2;
            if (x < 0 || y < 0 || x >= Map::N - 1 || y >= Map::N - 1) continue;
            const Vec2 at{Fixed::fromRaw(static_cast<int64_t>(x * 65536)), Fixed::fromRaw(static_cast<int64_t>(y * 65536))};
            const float h = m.height(at).toFloat(), light = h - m.height(at + Vec2{0.8_fx, -0.8_fx}).toFloat();     // from the upper left
            const auto tile = static_cast<size_t>(Map::idx(tileOf(at)));
            Ink c = mix({0.36f, 0.42f, 0.22f}, {0.60f, 0.52f, 0.36f}, h / 6);
            c = mix(c, {0.12f, 0.26f, 0.14f}, m.forest[tile] / 255.0f * 0.8f);
            if (h < 0) c = mix({0.32f, 0.50f, 0.58f}, {0.10f, 0.22f, 0.36f}, -h);
            if (!m.passableGround(tileOf(at)) && h > 0) c = mix({0.30f, 0.27f, 0.25f}, {0.55f, 0.53f, 0.52f}, (h - 5) / 12);
            c = mix(c, {0.95f, 0.97f, 1.0f}, w.ground().snow[tile] / 700.0f);
            p.set(ox + i, oy + j, c * std::clamp(1.0f - light * 0.30f, 0.45f, 1.45f));
        }
    for (const auto& way : m.ways)
        for (size_t i = 1; i < way.size(); ++i) {
            const auto [x0, y0] = spot(center(way[i - 1]));
            const auto [x1, y1] = spot(center(way[i]));
            p.line(x0, y0, x1, y1, 0.6f, {0.85f, 0.15f, 0.1f});
        }
    for (const Entity& e : w.entities()) {
        const auto [x, y] = spot(e.pos);
        const float r = std::max(1.0f, k * 1.6f);
        switch (e.type) {
            case Type::Gatherer: case Type::Hunter: p.dot(x, y, r, e.owner == 1 ? Ink{1, 0.9f, 0.3f} : Ink{0.4f, 0.7f, 1}); break;
            case Type::Hearth: case Type::Campfire: p.dot(x, y, r * 1.6f, {1, 0.55f, 0.1f}); break;
            case Type::Cave: p.dot(x, y, r * 1.8f, {0, 0, 0}); break;
            case Type::Deer: p.dot(x, y, r, {0.95f, 0.55f, 0.2f}); break;
            case Type::Mammoth: p.dot(x, y, r * 1.5f, {0.35f, 0.2f, 0.1f}); break;
            case Type::Seal: p.dot(x, y, r, {0.8f, 0.85f, 0.9f}); break;
            case Type::Wolf: case Type::Lion: case Type::Bear: p.dot(x, y, r, {0.9f, 0.1f, 0.1f}); break;
            case Type::BerryBush: p.dot(x, y, r, {0.8f, 0.2f, 0.7f}); break;
            case Type::Flint: p.dot(x, y, r * 0.8f, {0.7f, 0.7f, 0.75f}); break;
            case Type::Shoal: p.dot(x, y, r * 0.8f, {0.7f, 0.9f, 1}); break;
            case Type::Tree: p.dot(x, y, 0.5f, {0.07f, 0.17f, 0.09f}); break;
            default: break;
        }
    }
}

void describe(const World& w, uint64_t seed) {
    std::map<std::string, int> count;
    for (const Entity& e : w.entities()) if (e.type != Type::None) ++count[def(e.type).name];
    std::printf("%llu:", static_cast<unsigned long long>(seed));
    for (const auto& [name, n] : count) std::printf(" %s %d,", name.c_str(), n);
    std::printf("\n");
    for (const auto& way : w.map().ways) {
        Fixed length, climb, top = -10;
        for (size_t i = 1; i < way.size(); ++i) {
            length += distance(center(way[i - 1]), center(way[i]));
            climb += max(w.map().height(way[i]) - w.map().height(way[i - 1]), 0);
        }
        for (const Tile t : way) top = max(top, w.map().height(t));
        std::printf("    way: %d tiles as the crow flies from point to point, climbs %.1f, highest point %.1f\n", length.floor(), climb.toFloat(), top.toFloat());
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::fputs(kHelp, stdout); return 1; }
    const std::string what = argv[1];
    if (what != "valley" && what != "crossing") {
        const std::optional<Saved> s = readSave(what);
        if (!s) { std::printf("cannot read %s\n", argv[1]); return 1; }
        Picture p(1024, 1024);
        draw(s->world, p, 0, 0, 1024);
        return p.save(argv[2]) ? 0 : 1;
    }
    if (argc < 4) { std::fputs(kHelp, stdout); return 1; }
    const uint64_t seed = std::strtoull(argv[2], nullptr, 10);
    const int columns = argc > 4 ? std::clamp(std::atoi(argv[4]), 1, 6) : 1, size = columns == 1 ? 1024 : 1500 / columns;
    Picture p(size * columns, size * columns);
    for (int i = 0; i < columns * columns; ++i) {
        const World w(seed + static_cast<uint64_t>(i), what == "valley" ? Land::Valley : Land::Crossing);
        draw(w, p, i % columns * size, i / columns * size, size);
        describe(w, seed + static_cast<uint64_t>(i));
    }
    return p.save(argv[3]) ? 0 : 1;
}
