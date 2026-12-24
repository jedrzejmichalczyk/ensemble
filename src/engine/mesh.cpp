#include "engine/mesh.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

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

void MeshBuilder::put(vec3 p, vec2 at) {
    const vec3 q(xf_ * vec4(p, 1)), out = q - vec3(heart_);
    const float far = heart_.w > 0 ? std::clamp(glm::length(out) / heart_.w, 0.0f, 1.0f) : 1.0f;
    const vec3 lean = round_ > 0 && glm::length(out) > 1e-5f ? glm::normalize(out) * round_ : vec3(0);
    soup_.push_back({q, unpackRgb(rgb_) * (0.38f + 0.62f * far * std::sqrt(far)), team_, flat_, part_, matter_, at, thick_, lean});
    wind_.push_back(windLo_);
}
void MeshBuilder::tri(vec3 a, vec3 b, vec3 c) { for (vec3 p : {a, b, c}) put(p, vec2(0.5f)); }
void MeshBuilder::corner(vec3 a, vec3 b, vec3 c, vec4 u, vec2 w) { put(a, {u.x, u.y}), put(b, {u.z, u.w}), put(c, w); }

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
    std::vector<float> along(n, 0.0f);
    vec3 side(1, 0, 0);
    for (size_t i = 0; i < n; ++i) {
        const vec3 dir = glm::normalize(spine[std::min(i + 1, n - 1)] - spine[i ? i - 1 : 0]);
        if (std::abs(glm::dot(side, dir)) > 0.95f) side = vec3(0, 0, 1);
        side = glm::normalize(side - dir * glm::dot(side, dir));
        const vec3 up = glm::cross(dir, side);
        if (i) along[i] = along[i - 1] + glm::distance(vec3(xf_ * vec4(spine[i], 1)), vec3(xf_ * vec4(spine[i - 1], 1)));
        for (int s = 0; s < sides; ++s) {
            const float a = glm::two_pi<float>() * static_cast<float>(s) / static_cast<float>(sides);
            rings[i].push_back(spine[i] + (side * std::cos(a) + up * std::sin(a)) * radii[i]);
        }
    }
    const auto S = static_cast<size_t>(sides);
    thick_ = *std::max_element(radii.begin(), radii.end()) * glm::length(vec3(xf_[0]));      // the same all along, or the grain would jump
    for (size_t i = 0; i + 1 < n; ++i)
        for (size_t s = 0; s < S; ++s) {
            const size_t t = (s + 1) % S;
            const float u = static_cast<float>(s) / static_cast<float>(S), w = static_cast<float>(s + 1) / static_cast<float>(S);
            corner(rings[i][s], rings[i][t], rings[i + 1][t], {u, along[i] / 4, w, along[i] / 4}, {w, along[i + 1] / 4});
            corner(rings[i][s], rings[i + 1][t], rings[i + 1][s], {u, along[i] / 4, w, along[i + 1] / 4}, {u, along[i + 1] / 4});
        }
    thick_ = 0;
    for (size_t s = 0; s < S; ++s) {
        const size_t t = (s + 1) % S;
        if (radii.front() > 1e-3f) tri(spine.front(), rings.front()[t], rings.front()[s]);
        if (radii.back() > 1e-3f) tri(spine.back(), rings.back()[s], rings.back()[t]);
    }
    end();
}

void MeshBuilder::bough(const std::vector<vec3>& p, const std::vector<float>& r, int sides, int steps) {
    std::vector<vec3> spine;
    std::vector<float> radii;
    const size_t n = p.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        const vec3 a = p[i ? i - 1 : 0], b = p[i], c = p[i + 1], d = p[std::min(i + 2, n - 1)];
        for (int k = 0; k < steps; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(steps);
            spine.push_back(0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t));
            radii.push_back(glm::mix(r[i], r[i + 1], t));
        }
    }
    spine.push_back(p.back());
    radii.push_back(r.back());
    tube(spine, radii, sides);
}

MeshBuilder& MeshBuilder::blob(vec3 c, vec3 r, float lump, int rings, int sides, uint32_t seed) {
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
    return *this;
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
    const vec4 low(0.5f, 0, 1, 0.45f), high(0.5f, 0, 0.5f, 1);
    corner(base, r, tip, low, {0.5f, 1}); corner(base, tip, l, high, {0, 0.45f});
    corner(base, tip, r, high, {1, 0.45f}); corner(base, l, tip, {0.5f, 0, 0, 0.45f}, {0.5f, 1});
    end();
}

void MeshBuilder::blade(vec3 base, vec3 tip, float width, float bend, int steps) {
    begin();
    const vec3 dir = tip - base, lean = glm::length(vec3(dir.x, 0, dir.z)) < 1e-4f ? vec3(1, 0, 0) : glm::normalize(vec3(dir.x, 0, dir.z));
    const vec3 side = glm::normalize(vec3(-lean.z, 0, lean.x)) * width;
    // it rises before it bows: a little less out at first, a little less high at the end
    auto at = [&](float t) { return base + dir * t + vec3(0, 1, 0) * (bend * 4 * t * (1 - t)) - lean * (bend * 1.6f * t * (1 - t)); };
    for (int i = 0; i < steps; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(steps), t1 = static_cast<float>(i + 1) / static_cast<float>(steps);
        const float w0 = 1 - t0 * t0 * 0.75f, w1 = 1 - t1 * t1 * 0.75f;
        const vec3 a = at(t0) - side * w0, b = at(t0) + side * w0, c = at(t1) + side * w1, d = at(t1) - side * w1, e = at(t1);
        if (i + 1 == steps) {
            corner(a, b, e, {0, t0, 1, t0}, {0.5f, 1}); corner(b, a, e, {1, t0, 0, t0}, {0.5f, 1});
        } else {
            corner(a, b, c, {0, t0, 1, t0}, {1, t1}); corner(a, c, d, {0, t0, 1, t1}, {0, t1});
            corner(b, a, d, {1, t0, 0, t0}, {0, t1}); corner(b, d, c, {1, t0, 0, t1}, {1, t1});
        }
    }
    end();
}

void MeshBuilder::card(vec3 base, vec3 tip, vec3 side, float fold, float bow) {
    begin();
    const vec3 up = glm::normalize(glm::cross(side, tip - base)), mid = (base + tip) * 0.5f + up * bow, drop = up * fold;
    const vec3 rib[] = {base, mid, tip};
    for (int i = 0; i < 2; ++i) {
        const float v0 = 0.5f * static_cast<float>(i), v1 = v0 + 0.5f;
        for (const float s : {-1.0f, 1.0f}) {
            const vec3 a = rib[i], b = rib[i + 1], c = b + side * s - drop, d = a + side * s - drop;
            const float u = 0.5f + 0.5f * s;
            corner(a, b, c, {0.5f, v0, 0.5f, v1}, {u, v1}); corner(a, c, d, {0.5f, v0, u, v1}, {u, v0});
            corner(a, c, b, {0.5f, v0, u, v1}, {0.5f, v1}); corner(a, d, c, {0.5f, v0, u, v0}, {u, v1});
        }
    }
    end();
}

void MeshBuilder::leaflet(vec3 base, vec3 tip, vec3 side) {
    begin();
    const vec3 a = base - side, b = base + side, c = tip + side, d = tip - side;
    corner(a, b, c, {0, 0, 1, 0}, {1, 1}); corner(a, c, d, {0, 0, 1, 1}, {0, 1});
    corner(a, c, b, {0, 0, 1, 1}, {1, 0}); corner(a, d, c, {0, 0, 0, 1}, {1, 1});
    end();
}

void MeshBuilder::skin(const std::vector<vec3>& points, const std::vector<uint32_t>& triangles, const std::vector<vec3>& colors, const std::vector<float>& team) {
    begin();
    for (const uint32_t i : triangles) {
        put(points[i], vec2(0.5f));
        soup_.back().color *= colors[i];
        if (!team.empty()) soup_.back().team = team[i];
    }
    end();
}

MeshRange MeshBuilder::finish() {
    using Key = std::array<int, 4>;
    struct Mix { size_t operator()(const Key& k) const { uint64_t h = 0; for (const int v : k) h = (h ^ static_cast<uint32_t>(v)) * 0x9e3779b97f4a7c15ull, h ^= h >> 29; return static_cast<size_t>(h); } };
    auto key = [](const Corner& c) {
        const glm::ivec3 q(glm::round(c.p * 4096.0f));
        return Key{q.x, q.y, q.z, c.part};
    };
    std::unordered_map<Key, vec3, Mix> smooth;
    smooth.reserve(soup_.size() / 3);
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
        vec3 n = c.flat ? face[i / 3] : s;
        if (const float how = glm::length(c.out); how > 0) {
            n = n * (1 - how) + c.out;
            n = glm::length(n) > 1e-4f ? glm::normalize(n) : c.out / how;
        }
        out_.push_back({c.p, {snorm(n.x), snorm(n.y), snorm(n.z), snorm(wind_[i])},
                        {unorm(c.at.x), unorm(c.at.y), static_cast<uint8_t>(c.matter), unorm(c.thick * 2)},
                        {unorm(c.color.r), unorm(c.color.g), unorm(c.color.b), unorm(c.team)}});
    }
    soup_.clear();
    wind_.clear();
    *this = [this] { MeshBuilder fresh; fresh.out_ = std::move(out_); return fresh; }();
    return range;
}

uint32_t MeshBuilder::append(const MeshBuilder& other) {
    const auto from = static_cast<uint32_t>(out_.size());
    out_.insert(out_.end(), other.out_.begin(), other.out_.end());
    return from;
}

}  // namespace engine
