#include "engine/mesh.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <map>
#include <tuple>

namespace engine {
using glm::vec2, glm::vec3, glm::vec4;

float hash01(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return static_cast<float>(n & 0xFFFFFF) / 16777216.0f;
}

namespace {
vec3 unpackRgb(uint32_t c) { return vec3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0f; }
int8_t snorm(float v) { return static_cast<int8_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127)); }
uint8_t unorm(float v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }
}  // namespace

void MeshBuilder::tri(vec3 a, vec3 b, vec3 c) {
    for (vec3 p : {a, b, c}) {
        soup_.push_back({vec3(xf_ * vec4(p, 1)), unpackRgb(rgb_), team_, ink_, flat_, part_});
        wind_.push_back(windLo_);
    }
}

void MeshBuilder::end() {  // spread the wind weight from the bottom of the part to its top
    if (windLo_ == windHi_) return;
    float lo = 1e9f, hi = -1e9f;
    for (size_t i = partStart_; i < soup_.size(); ++i) { lo = std::min(lo, soup_[i].p.y); hi = std::max(hi, soup_[i].p.y); }
    for (size_t i = partStart_; i < soup_.size(); ++i)
        wind_[i] = glm::mix(windLo_, windHi_, (soup_[i].p.y - lo) / std::max(hi - lo, 1e-4f));
}

void MeshBuilder::tube(const std::vector<vec3>& spine, const std::vector<float>& radii, int sides) {
    begin();
    const size_t n = spine.size();
    std::vector<std::vector<vec3>> rings(n);
    vec3 side(1, 0, 0);
    for (size_t i = 0; i < n; ++i) {
        const vec3 dir = glm::normalize(spine[std::min(i + 1, n - 1)] - spine[i ? i - 1 : 0]);
        if (std::abs(glm::dot(side, dir)) > 0.95f) side = vec3(0, 0, 1);
        side = glm::normalize(side - dir * glm::dot(side, dir));
        const vec3 up = glm::cross(dir, side);
        for (int s = 0; s < sides; ++s) {
            const float a = glm::two_pi<float>() * static_cast<float>(s) / static_cast<float>(sides);
            rings[i].push_back(spine[i] + (side * std::cos(a) + up * std::sin(a)) * radii[i]);
        }
    }
    const auto S = static_cast<size_t>(sides);
    for (size_t i = 0; i + 1 < n; ++i)
        for (size_t s = 0; s < S; ++s) {
            const size_t t = (s + 1) % S;
            quad(rings[i][s], rings[i][t], rings[i + 1][t], rings[i + 1][s]);
        }
    for (size_t s = 0; s < S; ++s) {
        const size_t t = (s + 1) % S;
        if (radii.front() > 1e-3f) tri(spine.front(), rings.front()[t], rings.front()[s]);
        if (radii.back() > 1e-3f) tri(spine.back(), rings.back()[s], rings.back()[t]);
    }
    end();
}

void MeshBuilder::blob(vec3 c, vec3 r, float lump, int rings, int sides, uint32_t seed) {
    begin();
    auto at = [&](int i, int j) {
        const float v = glm::pi<float>() * static_cast<float>(i) / static_cast<float>(rings);
        const float u = glm::two_pi<float>() * static_cast<float>(j % sides) / static_cast<float>(sides);
        const vec3 d(std::sin(v) * std::cos(u), std::cos(v), -std::sin(v) * std::sin(u));
        const bool pole = i == 0 || i == rings;
        const float k = 1 + lump * (hash01(seed * 7919u + static_cast<uint32_t>(i * 131 + (pole ? 0 : j % sides))) * 2 - 1);
        return c + d * r * k;
    };
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < sides; ++j) {
            if (i > 0) tri(at(i, j), at(i + 1, j), at(i, j + 1));
            if (i < rings - 1) tri(at(i, j + 1), at(i + 1, j), at(i + 1, j + 1));
        }
    end();
}

void MeshBuilder::lathe(const std::vector<vec2>& profile, int sides, float jag, uint32_t seed, bool twoSided) {
    begin();
    const int n = static_cast<int>(profile.size());
    auto at = [&](int i, int j) {
        const int k = j % sides;
        float a = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(sides);
        vec2 p = profile[static_cast<size_t>(i)];
        const uint32_t h = seed * 977u + static_cast<uint32_t>(k * 31 + i * 7);
        if (jag > 0 && i == n - 1) {
            const float up = (k & 1) ? 1.0f : 0.0f;
            p.y += jag * (up * 0.9f + hash01(h) * 0.5f);
            p.x *= 1 - 0.28f * up + 0.16f * (hash01(h + 5) - 0.5f);
        } else if (p.x > 0.001f) {
            p.x *= 1 + 0.12f * (hash01(h) - 0.5f);
        }
        a += 0.1f * (hash01(h + 9) - 0.5f);
        return vec3(std::cos(a) * p.x, p.y, -std::sin(a) * p.x);
    };
    for (int i = 0; i + 1 < n; ++i)
        for (int j = 0; j < sides; ++j) {
            const vec3 a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
            if (glm::distance(a, d) > 1e-5f) tri(a, c, d);
            if (glm::distance(b, c) > 1e-5f) tri(a, b, c);
            if (twoSided) { tri(a, d, c); tri(a, c, b); }
        }
    end();
}

void MeshBuilder::leaf(vec3 base, vec3 tip, float width) {
    begin();
    const vec3 dir = tip - base;
    vec3 side = glm::cross(dir, vec3(0, 1, 0));
    side = glm::length(side) < 1e-4f ? vec3(1, 0, 0) : glm::normalize(side);
    const vec3 mid = base + dir * 0.45f, l = mid - side * width, r = mid + side * width;
    tri(base, r, tip); tri(base, tip, l);
    tri(base, tip, r); tri(base, l, tip);
    end();
}

MeshRange MeshBuilder::finish() {
    using Key = std::tuple<int, int, int, int>;
    auto key = [](const Corner& c) {
        const glm::ivec3 q(glm::round(c.p * 4096.0f));
        return Key{q.x, q.y, q.z, c.part};
    };
    std::map<Key, vec3> smooth;
    std::vector<vec3> face(soup_.size() / 3);
    for (size_t t = 0; t < face.size(); ++t) {
        const Corner* c = &soup_[t * 3];
        const vec3 n = glm::cross(c[1].p - c[0].p, c[2].p - c[0].p);  // area weighted
        face[t] = glm::length(n) > 1e-9f ? glm::normalize(n) : vec3(0, 1, 0);
        for (int i = 0; i < 3; ++i) smooth[key(c[i])] += n;
    }
    const MeshRange range{static_cast<uint32_t>(out_.size()), static_cast<uint32_t>(soup_.size())};
    for (size_t i = 0; i < soup_.size(); ++i) {
        const Corner& c = soup_[i];
        vec3 s = smooth[key(c)];
        s = glm::length(s) > 1e-9f ? glm::normalize(s) : face[i / 3];
        const vec3 n = c.flat ? face[i / 3] : s;
        out_.push_back({c.p, {snorm(n.x), snorm(n.y), snorm(n.z), snorm(wind_[i])},
                        {snorm(s.x), snorm(s.y), snorm(s.z), snorm(c.ink)},
                        {unorm(c.color.r), unorm(c.color.g), unorm(c.color.b), unorm(c.team)}});
    }
    soup_.clear();
    wind_.clear();
    *this = [this] { MeshBuilder fresh; fresh.out_ = std::move(out_); return fresh; }();
    return range;
}

}  // namespace engine
