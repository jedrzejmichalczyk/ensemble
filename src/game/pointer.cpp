#include "game/pointer.h"
#include "engine/host.h"
#include "engine/mesh.h"
#include <SDL3/SDL_surface.h>
#include <algorithm>
#include <cmath>

namespace game {

namespace {

using glm::vec2, glm::vec3, glm::vec4;

constexpr vec2 kTip{0.055f, 0.045f};            // everything here in parts of the picture
constexpr vec2 kWay{0.6428f, 0.7660f};          // from the tip to the end of the handle
constexpr float kBlade = 0.70f, kEnd = 1.16f;   // where the one and the other are over

float soft(float a, float b, float x) { return glm::smoothstep(a, b, x); }

// One point of the blade, its handle and the thread on it: colour, and how much of it there is.
vec4 blade(vec2 at, vec3 stone, vec3 glow) {
    const vec2 d = at - kTip;
    const float t = glm::dot(d, kWay), x = d.x * kWay.y - d.y * kWay.x;       // along it, and across: above 0 is up and to the right
    if (t < -0.02f || t > kEnd + 0.03f) return {};
    vec4 c(0);
    const float s = std::clamp(t / kBlade, 0.0f, 1.0f);
    const float bite = 0.010f * std::abs(std::sin(t * 31.0f + (x > 0 ? 0.8f : 2.1f)));       // the edge is worked
    const float wide = 0.150f * (s < 0.62f ? std::pow(s / 0.62f, 0.86f) : 1.0f - 0.70f * soft(0.62f, 1.0f, s)) - (s > 0.10f && s < 0.9f ? bite : 0.0f);      // a point, shoulders, a tang
    if (t > kBlade - 0.12f) {                   // bone, a little bent, thicker at its end
        const float bend = 0.022f * std::sin((t - kBlade) * 5.0f), q = std::abs(x - bend);
        const float half = 0.050f + 0.026f * soft(kEnd - 0.12f, kEnd - 0.02f, t) - 0.10f * std::max(t - kEnd + 0.03f, 0.0f);
        if (q < half && t < kEnd) {
            const float round = std::sqrt(std::max(1 - q * q / (half * half), 0.0f)), side = (x - bend) / half;
            c = vec4(glm::mix(vec3(0.44f, 0.31f, 0.20f), vec3(0.96f, 0.88f, 0.70f), std::clamp(0.30f + 0.55f * round + 0.30f * side, 0.0f, 1.0f)), 1);
            if (std::abs(t - kEnd + 0.17f) < 0.012f || std::abs(t - kEnd + 0.13f) < 0.012f) c = vec4(vec3(c) * vec3(0.62f, 0.30f, 0.20f), 1);     // notches, ochre in them
        }
    }
    if (t < kBlade && std::abs(x) < wide) {
        // flakes struck off from both edges towards the ridge, each of them a hollow of its own
        const float ridge = 0.016f * std::sin(t * 17.0f), side = x > ridge ? 1.0f : -1.0f, out = std::abs(x - ridge) / std::max(wide, 0.01f);
        const float row = t * 11.5f + out * 0.9f + (side > 0 ? 0.45f : 0.0f), k = std::floor(row), f = row - k;
        const uint32_t h = static_cast<uint32_t>(static_cast<int>(k) + 7) * 31u + (side > 0 ? 5u : 0u) + (out > 0.55f ? 13u : 0u);
        float light = 0.52f + side * 0.20f + 0.26f * (engine::hash01(h) - 0.5f) + 0.22f * (f - 0.5f);
        light += 0.35f * soft(0.10f, 0.0f, out) + 0.30f * soft(0.80f, 1.0f, out) * (side > 0 ? 1.0f : 0.4f);       // the ridge shines, and light comes through the edge
        const vec3 thin = glm::mix(stone, vec3(1.0f, 0.93f, 0.78f), 0.55f);
        c = vec4(glm::mix(stone * light * 1.55f, thin, 0.55f * soft(0.72f, 1.0f, out)), 1);
        const float wet = soft(0.50f, 0.18f, s + 0.10f * std::sin(x * 60.0f));                                      // what the tip has been dipped in
        c = vec4(glm::mix(vec3(c), glow * (0.55f + light), wet * (glow.x > 0 ? 0.85f : 0.0f)), 1);
    }
    if (const float q = std::abs(t - kBlade + 0.02f); q < 0.082f && std::abs(x) < 0.078f - 0.25f * q) {            // sinew round and round
        const float turn = std::sin((t + x * 0.35f) * 135.0f), side = x / 0.078f;
        c = vec4(vec3(0.70f, 0.20f, 0.10f) * (0.72f + 0.26f * turn + 0.38f * side), 1);
    }
    return c;
}

// Where to: three arrowheads pointing at the spot, as if somebody had laid them round it.
vec4 aim(vec2 at) {
    const vec2 d = at - vec2(0.5f);
    vec2 q(0);
    for (int i = 0; i < 3; ++i) {               // whichever of them is nearest
        const float a = (0.25f + static_cast<float>(i) / 3) * 6.28318f;
        const vec2 way(std::cos(a), std::sin(a));
        if (const float r = glm::dot(d, way); r > q.x) q = {r, d.y * way.x - d.x * way.y};
    }
    const float t = (q.x - 0.12f) / 0.34f, off = std::abs(q.y);
    if (glm::length(d) < 0.030f) return {0.98f, 0.90f, 0.72f, 1};
    const float wide = 0.135f * std::pow(std::max(t, 0.0f), 0.90f);
    if (t < 0 || off > wide || t > 0.74f + 0.26f * std::min(off / 0.10f, 1.0f)) return {};         // barbed: the back is hollow
    const float out = off / wide, light = 0.62f + (q.y > 0 ? 0.22f : -0.12f) + 0.30f * soft(0.15f, 0.0f, out);
    return vec4(glm::mix(vec3(0.86f, 0.24f, 0.11f) * light * 1.25f, vec3(1.0f, 0.72f, 0.48f), 0.5f * soft(0.70f, 1.0f, out)), 1);
}

vec4 painted(Pointing what, vec2 at) {
    switch (what) {
        case Pointing::Own: return blade(at, {0.86f, 0.62f, 0.30f}, vec3(0));
        case Pointing::Take: return blade(at, {0.46f, 0.47f, 0.50f}, {0.50f, 0.66f, 0.24f});
        case Pointing::Strike: return blade(at, {0.46f, 0.47f, 0.50f}, {0.86f, 0.12f, 0.06f});
        case Pointing::Aim: return aim(at);
        default: return blade(at, {0.46f, 0.47f, 0.50f}, vec3(0));
    }
}

}  // namespace

std::vector<uint8_t> paintPointer(Pointing what, int size) {
    constexpr int kFine = 4;
    const int n = size * kFine;
    std::vector<vec4> fine(static_cast<size_t>(n * n));
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) fine[static_cast<size_t>(y * n + x)] = painted(what, (vec2(x, y) + 0.5f) / static_cast<float>(n));
    // a dark line round everything: it has to be seen on snow as well as at night
    const int reach = std::max(n * 9 / 256, 2);
    std::vector<uint8_t> out(static_cast<size_t>(size * size * 4));
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            vec3 sum(0);
            float there = 0;
            for (int k = 0; k < kFine * kFine; ++k) {
                const int px = x * kFine + k % kFine, py = y * kFine + k / kFine;
                vec4 c = fine[static_cast<size_t>(py * n + px)];
                for (int j = -reach; j <= reach && c.a <= 0; ++j)
                    for (int i = -reach; i <= reach; ++i)
                        if (i * i + j * j <= reach * reach && px + i >= 0 && py + j >= 0 && px + i < n && py + j < n && fine[static_cast<size_t>((py + j) * n + px + i)].a > 0) {
                            c = {0.07f, 0.045f, 0.03f, 1};
                            break;
                        }
                sum += vec3(c) * c.a, there += c.a;
            }
            const vec3 c = there > 0 ? glm::clamp(sum / there, 0.0f, 1.0f) : vec3(0);
            uint8_t* p = &out[static_cast<size_t>((y * size + x) * 4)];
            for (int i = 0; i < 3; ++i) p[i] = static_cast<uint8_t>(c[i] * 255 + 0.5f);
            p[3] = static_cast<uint8_t>(there * 255 / (kFine * kFine) + 0.5f);
        }
    return out;
}

glm::ivec2 tipOf(Pointing what, int size) {
    return glm::ivec2(static_cast<float>(size) * (what == Pointing::Aim ? vec2(0.5f) : kTip));
}

Pointer::Pointer() {
    const int size = engine::kBrowser ? 32 : 40;         // a browser takes a larger one away near the edge of the page
    for (size_t i = 0; i < cursors_.size(); ++i) {
        const auto what = static_cast<Pointing>(i);
        std::vector<uint8_t> small = paintPointer(what, size), large = paintPointer(what, size * 2);
        SDL_Surface* one = SDL_CreateSurfaceFrom(size, size, SDL_PIXELFORMAT_RGBA32, small.data(), size * 4);
        SDL_Surface* two = SDL_CreateSurfaceFrom(size * 2, size * 2, SDL_PIXELFORMAT_RGBA32, large.data(), size * 8);
        if (one && two) SDL_AddSurfaceAlternateImage(one, two);        // for screens with twice the pixels
        const glm::ivec2 tip = tipOf(what, size);
        if (one) cursors_[i] = SDL_CreateColorCursor(one, tip.x, tip.y);          // null where there is no mouse: then the system's own stays
        SDL_DestroySurface(two);
        SDL_DestroySurface(one);
    }
}

Pointer::~Pointer() {
    for (SDL_Cursor* c : cursors_)
        if (c) SDL_DestroyCursor(c);
}

void Pointer::show(Pointing what) {
    if (what == now_) return;
    now_ = what;
    if (SDL_Cursor* c = cursors_[static_cast<size_t>(what)]) SDL_SetCursor(c);
}

}  // namespace game
