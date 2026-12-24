#include "game/land.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <glm/gtc/constants.hpp>
#include <thread>
#include "engine/host.h"

namespace game {
using glm::vec2, glm::vec3, glm::vec4;

namespace {
constexpr float kPi = glm::pi<float>();

float hashed(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0f;
}

// x = value, yz = gradient
vec3 noised(vec2 p, uint32_t seed) {
    const vec2 i = glm::floor(p), f = p - i;
    const vec2 u = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f), du = 30.0f * f * f * (f * (f - 2.0f) + 1.0f);
    const int x = static_cast<int>(i.x), y = static_cast<int>(i.y);
    const float a = hashed(x, y, seed), b = hashed(x + 1, y, seed), c = hashed(x, y + 1, seed), d = hashed(x + 1, y + 1, seed), k = a - b - c + d;
    return {a + (b - a) * u.x + (c - a) * u.y + k * u.x * u.y, du.x * (b - a + k * u.y), du.y * (c - a + k * u.x)};
}
float noise(vec2 p, uint32_t seed) { return noised(p, seed).x; }
float fbm(vec2 p, uint32_t seed, int octaves) {
    float sum = 0, a = 0.5f, all = 0;
    for (int i = 0; i < octaves; ++i) { sum += a * noise(p, seed + static_cast<uint32_t>(i)); all += a; a *= 0.5f; p = p * 2.03f + 17.1f; }
    return sum / all;
}
float smooth(float from, float to, float x) { x = std::clamp((x - from) / (to - from), 0.0f, 1.0f); return x * x * (3 - 2 * x); }

void inParallel(int n, const std::function<void(int)>& work) {
    std::atomic<int> next{0};
    auto run = [&] { for (int i; (i = next++) < n;) work(i); };
    std::vector<std::thread> hands;
    if (!engine::kBrowser) for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency(), 1u, 8u); ++i) hands.emplace_back(run);
    run();
    for (auto& t : hands) t.join();
}
}  // namespace

vec3 Land::place(vec2 at) const {
    const vec3 p = vec3(eye.x, 0, eye.y) + aside() * at.x + ahead() * at.y;
    return {p.x, height(at), p.z};
}
vec2 Land::from(vec2 world) const {
    const vec3 d(world.x - eye.x, 0, world.y - eye.y);
    return {glm::dot(d, aside()), glm::dot(d, ahead())};
}

// Ice and water eat at a slope the more, the steeper it is: every finer layer counts less where the coarser ones already slant.
float Land::mountains(vec2 at, int octaves) const {
    const float far = glm::length(at);
    if (far < range * 0.6f) return 0;
    const vec2 bent = at + (vec2(noise(at / 210.0f, seed + 90), noise(at / 210.0f, seed + 91)) - 0.5f) * 120.0f;
    const float rise = smooth(range, range + deep, glm::length(bent));
    if (rise <= 0 && horns.empty()) return 0;
    vec2 p = at / broad, d(0);
    float sum = 0, a = 1;
    for (int i = 0; i < octaves; ++i) {
        const vec3 n = noised(p, seed + static_cast<uint32_t>(i));
        d += vec2(n.y, n.z) * (i ? 1.0f : 0.6f);
        sum += a * n.x / (1 + glm::dot(d, d));
        a *= 0.5f;
        p = vec2(0.80f * p.x - 0.60f * p.y, 0.60f * p.x + 0.80f * p.y) * 2.02f + 9.7f;
    }
    float h = high * rise * (0.10f + 1.25f * std::pow(sum, 1.5f));
    if (passWide > 0) {
        const float off = (at.x / std::max(at.y, 1.0f) - pass) / passWide;
        h *= 1 - passLow * std::exp(-off * off);
    }
    for (const Horn& k : horns) {
        const vec2 e = (at - vec2(k.aside, k.ahead)) / k.wide;
        const float r = glm::length(e), turn = std::atan2(e.y, e.x);
        const float ribs = 1 + 0.30f * (noise(vec2(std::cos(turn), std::sin(turn)) * 1.9f + 7.0f, seed + 77) - 0.5f) * smooth(0.05f, 0.5f, r);
        const float cone = std::max(1 - r * ribs, 0.0f);
        h = std::max(h, k.high * std::pow(cone, 1.35f) * (0.78f + 0.42f * sum) + h * (1 - cone) * 0.9f);
    }
    return h;
}

float Land::plain(vec2 at) const {
    const float d = std::max(at.y, 0.0f), far = glm::length(at);
    float h = floor - drop * smooth(dropFrom, dropTo, d + (noise(at / 9.0f, seed + 60) - 0.5f) * 5.0f * smooth(dropFrom, dropFrom + 8, d));
    h += roll * ((fbm(at / 26.0f, seed + 40, 3) - 0.5f) * 1.5f * smooth(9, 50, far) + (fbm(at / 130.0f, seed + 50, 3) - 0.42f) * 15.0f * smooth(70, 330, far));
    h += (noise(at / 2.3f, seed + 44) - 0.5f) * 0.10f;
    // The ground keeps clear of the water, except where water is meant to be.
    h = std::max(h, 0.35f + 0.25f * noise(at / 17.0f, seed + 46));
    float wet = 0;
    if (river > 0) {
        const float mid = riverAt + riverRun * at.y + std::sin(at.y / 31.0f + 0.6f) * std::min(at.y * 0.16f, 11.0f) + std::sin(at.y / 83.0f) * std::min(at.y * 0.14f, 26.0f);
        wet = smooth(dropFrom + 6, dropFrom + 26, d) * (1 - smooth(river * 0.5f, river * 0.5f + 2.5f + at.y * 0.03f, std::abs(at.x - mid) + (noise(at / 4.0f, seed + 47) - 0.5f) * river * 0.4f));
    }
    if (lake.z > 0) {
        const vec2 e = (at - vec2(lake)) / vec2(lake.z, lake.w);
        wet = std::max(wet, 1 - smooth(0.82f, 1.12f, glm::length(e) + (fbm(at / 14.0f, seed + 48, 3) - 0.5f) * 0.5f));
    }
    return glm::mix(h, -0.8f, wet);
}

float Land::solid(vec2 at, int octaves) const { return plain(at) + mountains(at, octaves); }
float Land::height(vec2 at) const { return plain(at); }     // nobody goes near the mountains

// The mouth of a cave, seen from within: rock all round the opening, thick at the lip, with ledges and old breaks.
void Land::rock(Stage& out) const {
    constexpr int kRound = 300, kOut = 110;
    const float midX = (cave.left + cave.right) / 2, wide = (cave.right - cave.left) / 2;
    const auto first = static_cast<uint32_t>(out.vertices.size());
    std::vector<vec3> local(static_cast<size_t>((kRound + 1) * (kOut + 1)));       // aside, up, ahead
    for (int i = 0; i <= kRound; ++i) {
        const float a = kPi * (-0.10f + 1.20f * static_cast<float>(i) / kRound);     // from the right foot over the top to the left one
        const vec2 dir(std::cos(a), std::sin(a));
        // an arch, but no builder's arch
        const float torn = 1 + 0.34f * (fbm(dir * 1.7f + 3.0f, seed + 70, 2) - 0.5f) + 0.13f * (std::abs(noise(dir * 4.6f, seed + 73) - 0.5f) * 2 - 0.5f) + 0.035f * (noise(dir * 13.0f, seed + 74) - 0.5f);
        const vec2 lip(midX + dir.x * wide * torn * (1 + 0.16f * std::max(dir.y, 0.0f) * std::abs(dir.x)), dir.y * cave.top * torn);
        for (int k = 0; k <= kOut; ++k) {
            const float u = static_cast<float>(k) / kOut, go = 6.5f * u * u + 0.55f * u;                // away from the opening
            vec2 q = lip + glm::normalize(vec2(dir.x, dir.y * 1.1f)) * go;
            const float inner = smooth(0.0f, 0.75f, go);
            const vec2 bed = q * vec2(0.55f, 1.35f);                    // limestone breaks along its beds
            const float ledge = (fbm(bed * 1.1f + vec2(noise(q * 0.7f, seed + 81)) * 0.8f, seed + 80, 4) - 0.5f);
            const float layer = q.y * 2.1f + noise(q * 0.8f, seed + 83) * 2.0f, part = layer - std::floor(layer);     // each bed weathers back a little differently
            const float beds = glm::mix(hashed(static_cast<int>(std::floor(layer)), 5, seed), hashed(static_cast<int>(std::floor(layer)) + 1, 5, seed), smooth(0.72f, 1.0f, part)) * 0.34f;
            float d = cave.ahead + 1.5f * (1 - std::sqrt(inner * (2 - inner))) - inner * (0.10f + 0.075f * go * go * 0.55f);      // the lip turns outwards, the walls come round towards the eye
            d -= (ledge * 1.15f + beds + (noise(q * 5.5f, seed + 85) - 0.5f) * 0.09f) * smooth(0.0f, 1.3f, go);
            local[static_cast<size_t>(i * (kOut + 1) + k)] = {q.x, q.y, d};
        }
    }
    auto at = [&](int i, int k) { return local[static_cast<size_t>(std::clamp(i, 0, kRound) * (kOut + 1) + std::clamp(k, 0, kOut))]; };
    auto world = [](vec3 v) { return aside() * v.x + vec3(0, v.y, 0) + ahead() * v.z; };
    for (int i = 0; i <= kRound; ++i)
        for (int k = 0; k <= kOut; ++k) {
            const vec3 p = at(i, k);
            vec3 n = glm::cross(world(at(i, k + 1) - at(i, k - 1)), world(at(i + 1, k) - at(i - 1, k)));
            n = glm::length(n) > 1e-9f ? glm::normalize(n) : -ahead();
            out.vertices.push_back({vec3(eye.x, floor, eye.y) + world(p), n, 2.0f});
        }
    for (int i = 0; i < kRound; ++i)
        for (int k = 0; k < kOut; ++k) {
            const uint32_t a = first + static_cast<uint32_t>(i * (kOut + 1) + k), b = a + kOut + 1;
            for (uint32_t v : {a, b, a + 1, a + 1, b, b + 1}) out.indices.push_back(v);
        }
}

void Land::build(Stage& out, vec3 sun) const {
    static uint32_t serial = 0;
    out.serial = ++serial;
    out.vertices.clear();
    out.indices.clear();

    // --- one fan from the feet of the eye to beyond the last peak. Rings lie closer where the mountains are, for the line they draw on the sky.
    const int kAround = engine::kBrowser ? 520 : 960;
    std::vector<float> rings;
    for (float r = 0.7f; r < range * 0.7f; r *= engine::kBrowser ? 1.055f : 1.034f) rings.push_back(r);
    const float last = range + deep * 2.6f, step = engine::kBrowser ? 9.0f : 4.6f;
    for (float r = rings.back() + step; r < last; r += step) rings.push_back(r);
    const int R = static_cast<int>(rings.size()), stride = kAround + 1;
    constexpr float kHalf = 0.86f;
    out.vertices.resize(static_cast<size_t>(R * stride));

    // --- a coarse copy to look for the sun over
    constexpr int kGrid = 420;
    const float cell = last * 2 / kGrid;
    std::vector<float> coarse(static_cast<size_t>(kGrid * kGrid));
    inParallel(kGrid, [&](int y) {
        for (int x = 0; x < kGrid; ++x) coarse[static_cast<size_t>(y * kGrid + x)] = solid({(static_cast<float>(x) - kGrid / 2) * cell, static_cast<float>(y) * cell - 0.4f * last}, 5);
    });
    auto roughly = [&](vec2 p) {
        const float x = std::clamp(p.x / cell + kGrid / 2, 0.0f, kGrid - 1.01f), y = std::clamp((p.y + 0.4f * last) / cell, 0.0f, kGrid - 1.01f);
        const int xi = static_cast<int>(x), yi = static_cast<int>(y);
        auto g = [&](int a, int b) { return coarse[static_cast<size_t>((yi + b) * kGrid + xi + a)]; };
        return glm::mix(glm::mix(g(0, 0), g(1, 0), x - static_cast<float>(xi)), glm::mix(g(0, 1), g(1, 1), x - static_cast<float>(xi)), y - static_cast<float>(yi));
    };
    const vec2 sunward(glm::dot(sun, aside()), glm::dot(sun, ahead()));

    std::vector<vec2> flat(out.vertices.size());
    inParallel(R, [&](int i) {
        for (int j = 0; j <= kAround; ++j) {
            const float a = (static_cast<float>(j) / static_cast<float>(kAround) * 2 - 1) * kHalf;
            const vec2 p = vec2(std::sin(a), std::cos(a)) * rings[static_cast<size_t>(i)];
            const auto at = static_cast<size_t>(i * stride + j);
            flat[at] = p;
            const vec3 q = vec3(eye.x, 0, eye.y) + aside() * p.x + ahead() * p.y;
            out.vertices[at].pos = {q.x, solid(p, 9), q.z};
        }
    });
    inParallel(R, [&](int i) {
        for (int j = 0; j <= kAround; ++j) {
            auto pos = [&](int ii, int jj) { return out.vertices[static_cast<size_t>(std::clamp(ii, 0, R - 1) * stride + std::clamp(jj, 0, kAround))].pos; };
            StageVertex& v = out.vertices[static_cast<size_t>(i * stride + j)];
            const vec3 n = glm::cross(pos(i + 1, j) - pos(i - 1, j), pos(i, j + 1) - pos(i, j - 1));
            v.normal = glm::normalize(n.y < 0 ? -n : n);
            const vec2 p = flat[static_cast<size_t>(i * stride + j)];
            float open = 1;
            for (float t = cell * 1.2f; t < 1500 && open > 0; t *= 1.22f) {
                const float over = v.pos.y + 1.5f + sun.y * t - roughly(p + sunward * t);
                open = std::min(open, 0.5f + over / (t * 0.045f));      // the sun has a width, and so has the edge of a shadow
            }
            v.lit = std::clamp(open, 0.0f, 1.0f) * smooth(dusk, dusk + 45, v.pos.y);
            if (v.pos.y < 0) v.lit = std::max(v.pos.y, -1.0f);
        }
    });
    // water lies flat; its depth went into `lit`
    for (StageVertex& v : out.vertices) if (v.pos.y < 0) v.pos.y = 0, v.normal = {0, 1, 0};
    for (int i = 0; i + 1 < R; ++i)
        for (int j = 0; j < kAround; ++j) {
            const auto a = static_cast<uint32_t>(i * stride + j), b = a + static_cast<uint32_t>(stride);
            for (uint32_t v : {a, a + 1, b, b, a + 1, b + 1}) out.indices.push_back(v);
        }
    if (cave.top > 0) rock(out);

    // --- where people have walked
    constexpr int N = sim::Map::N;
    out.paint.assign(static_cast<size_t>(N * N * 4), 0);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const vec2 p = from({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f});
            float worn = 0;
            for (const Path& t : trodden) {
                const vec2 d = t.to - t.from;
                const float u = glm::dot(d, d) > 0 ? std::clamp(glm::dot(p - t.from, d) / glm::dot(d, d), 0.0f, 1.0f) : 0.0f;
                worn = std::max(worn, 1 - smooth(t.wide * 0.4f, t.wide, glm::distance(p, t.from + d * u)));
            }
            out.paint[static_cast<size_t>((y * N + x) * 4)] = static_cast<uint8_t>(worn * 255);
            if (cave.top > 0) out.paint[static_cast<size_t>((y * N + x) * 4 + 1)] = static_cast<uint8_t>(255 * (1 - smooth(cave.ahead - 0.8f, cave.ahead + 2.2f, p.y)));
        }
}

}  // namespace game
