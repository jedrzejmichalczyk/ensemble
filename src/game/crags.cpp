#include "game/crags.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include "engine/mesh.h"

namespace game {
using glm::vec2, glm::vec3;
using sim::Map;

namespace {
constexpr int N = Map::N;

float lump(vec2 p, uint32_t seed) {     // smooth noise, 0..1
    const vec2 cell = glm::floor(p), f = glm::smoothstep(vec2(0), vec2(1), p - cell);
    auto corner = [&](int dx, int dy) {
        return engine::hash01(seed + static_cast<uint32_t>(static_cast<int>(cell.x) + dx + 4096) * 7349u + static_cast<uint32_t>(static_cast<int>(cell.y) + dy + 4096) * 9151u);
    };
    return glm::mix(glm::mix(corner(0, 0), corner(1, 0), f.x), glm::mix(corner(0, 1), corner(1, 1), f.x), f.y);
}
float ridge(vec2 p, uint32_t seed) { return 1 - std::abs(lump(p, seed) * 2 - 1); }
}  // namespace

Crags::Crags(const Map& map) : map_(map), depth_(static_cast<size_t>(N + 1) * (N + 1)), foot_(depth_.size()), points_(static_cast<size_t>(kSide) * kSide) {
    for (int y = 0; y <= N; ++y)
        for (int x = 0; x <= N; ++x) {
            int around = 0, touching = 0;
            for (int j = -2; j < 2; ++j)
                for (int i = -2; i < 2; ++i) {
                    if (!at(x + i, y + j)) continue;
                    ++around;
                    touching += i >= -1 && i < 1 && j >= -1 && j < 1;
                }
            depth_[static_cast<size_t>(y * (N + 1) + x)] = touching < 4 ? 0.0f : static_cast<float>(around) / 16;
            float rock = 0, all = 0;
            for (int j = -3; j < 3; ++j)
                for (int i = -3; i < 3; ++i) {
                    const vec2 d(static_cast<float>(i) + 0.5f, static_cast<float>(j) + 0.5f);
                    const float w = std::exp(-glm::dot(d, d) / 2.4f);
                    all += w, rock += at(x + i, y + j) ? w : 0;
                }
            foot_[static_cast<size_t>(y * (N + 1) + x)] = rock / all;
        }
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) points_[static_cast<size_t>(y) * kSide + static_cast<size_t>(x)] = shape(x, y);
}

bool Crags::at(int x, int y) const { return Map::inside({x, y}) && !map_.passableGround({x, y}) && map_.height(sim::Tile{x, y}).toFloat() > 0.3f; }

const vec3& Crags::point(int gx, int gy) const { return points_[static_cast<size_t>(std::clamp(gy, 0, kSide - 1)) * kSide + static_cast<size_t>(std::clamp(gx, 0, kSide - 1))]; }

// Buttresses and gullies first, then ledges, then grain. All of it dies away towards the edge of the rock, so it meets the
// walkable ground without a gap.
vec3 Crags::shape(int gx, int gy) const {
    const int x = std::min(gx / kFine, N - 1), y = std::min(gy / kFine, N - 1);
    const vec2 f = vec2(gx - x * kFine, gy - y * kFine) / static_cast<float>(kFine), q = vec2(x, y) + f;
    auto blend = [&](auto&& v) { return glm::mix(glm::mix(v(x, y), v(x + 1, y), f.x), glm::mix(v(x, y + 1), v(x + 1, y + 1), f.x), f.y); };
    auto height = [&](int a, int b) { return map_.vertex(a, b).toFloat(); };
    const float h = blend(height), in = blend([&](int a, int b) { return depth_[static_cast<size_t>(b * (N + 1) + a)]; });
    vec3 p(q.x, h, q.y);
    if (in < 0.01f) return p;

    const vec2 fall(height(x, y) - height(x + 1, y), height(x, y) - height(x, y + 1));
    const float steep = std::min(glm::length(fall) / 0.9f, 1.0f);
    const vec2 out = steep > 0.02f ? glm::normalize(fall) : vec2(0);
    const float along = q.y * out.x - q.x * out.y;
    const float buttress = ridge(vec2(along * 0.42f, h * 0.10f), 71), rib = ridge(vec2(along * 1.25f, h * 0.22f), 97);
    const vec2 push = out * ((buttress - 0.45f) * 1.15f + (rib - 0.5f) * 0.40f) * steep * in;

    constexpr float kBed = 1.15f;       // the rock lies in beds of uneven thickness: flat on top, sheer in front
    const float bed = (h + lump(q * 0.35f, 13) * 1.6f) / kBed, inBed = bed - std::floor(bed);
    const float ledge = (glm::smoothstep(0.42f, 0.86f, inBed) - inBed) * kBed * 0.80f;
    const float broken = (lump(q * 0.8f, 29) - 0.5f) * 0.9f * (1 - steep) + (lump(q * 2.6f, 31) - 0.5f) * 0.22f;
    return p + vec3(push.x, (ledge + broken) * in, push.y);
}

vec3 Crags::smooth(int x, int y) const {
    auto at = [&](int a, int b) { return map_.vertex(std::clamp(a, 0, N), std::clamp(b, 0, N)).toFloat(); };
    auto normal = [&](int a, int b) { return glm::normalize(vec3(at(a - 1, b) - at(a + 1, b), 2, at(a, b - 1) - at(a, b + 1))); };
    const vec3 here = normal(x, y);
    const float brink = glm::smoothstep(0.0f, 0.12f, foot(x, y));
    if (brink <= 0) return here;
    vec3 round(0);                      // where the land breaks off the corners of the tiles would show; a brink is worn round
    for (int j = -2; j <= 2; ++j)
        for (int i = -2; i <= 2; ++i) round += normal(x + i, y + j) * std::exp(-static_cast<float>(i * i + j * j) / 2.6f);
    return glm::normalize(glm::mix(here, glm::normalize(round), brink));
}

void Crags::build(int x, int y, std::vector<GroundVertex>& out) const {
    for (int j = 0; j < kFine; ++j)
        for (int i = 0; i < kFine; ++i) {
            const int gx = x * kFine + i, gy = y * kFine + j;
            const glm::ivec2 corner[4] = {{gx, gy}, {gx, gy + 1}, {gx + 1, gy + 1}, {gx + 1, gy}};
            // split along the way the land falls less, or every straight break in a slope would come out as a saw
            const bool other = std::abs(point(gx, gy).y - point(gx + 1, gy + 1).y) > std::abs(point(gx, gy + 1).y - point(gx + 1, gy).y);
            for (const auto& t : {other ? std::array{0, 1, 3} : std::array{0, 1, 2}, other ? std::array{1, 2, 3} : std::array{0, 2, 3}}) {
                auto at = [&](int k) { return point(corner[t[static_cast<size_t>(k)]].x, corner[t[static_cast<size_t>(k)]].y); };
                const vec3 facet = glm::normalize(glm::cross(at(1) - at(0), at(2) - at(0)));
                for (int k : t) {       // broken, but not faceted like a gem: half way to the smooth form
                    const glm::ivec2 c = corner[k];
                    const vec3 soft = glm::cross(point(c.x, c.y + 1) - point(c.x, c.y - 1), point(c.x + 1, c.y) - point(c.x - 1, c.y));
                    const vec2 f = vec2(c.x - x * kFine, c.y - y * kFine) / static_cast<float>(kFine);
                    auto blend = [&](auto&& v) { return glm::mix(glm::mix(v(x, y), v(x + 1, y), f.x), glm::mix(v(x, y + 1), v(x + 1, y + 1), f.x), f.y); };
                    const float in = blend([&](int a, int b) { return depth_[static_cast<size_t>(b * (N + 1) + a)]; });
                    const vec3 rough = glm::normalize(glm::normalize(soft) * 0.62f + facet * 0.38f), even = glm::normalize(blend([&](int a, int b) { return smooth(a, b); }));
                    out.push_back({point(c.x, c.y), glm::normalize(glm::mix(even, rough, glm::smoothstep(0.0f, 0.30f, in))), blend([&](int a, int b) { return foot(a, b); })});   // no crease where the walkable ground begins
                }
            }
        }
}

}  // namespace game
