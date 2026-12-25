#include "engine/sculpt.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "engine/mesh.h"

namespace engine {
using glm::vec3, glm::vec4, glm::mat3, glm::mat4, glm::ivec3;

namespace {
int8_t sn(float v) { return static_cast<int8_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127)); }
uint8_t un(float v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }

float join(float a, float b, float k) {
    if (k <= 0) return std::min(a, b);
    const float h = std::max(k - std::abs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}

}  // namespace

SkinVertex pack(vec3 p, vec3 n, const Paint& a, float open) {
    SkinVertex v{};
    v.pos = p;
    v.normal[0] = sn(n.x), v.normal[1] = sn(n.y), v.normal[2] = sn(n.z), v.normal[3] = sn(a.ink);
    v.color[0] = un(a.color.r), v.color[1] = un(a.color.g), v.color[2] = un(a.color.b), v.color[3] = un(open);
    v.bone[0] = static_cast<uint8_t>(a.bone[0]), v.bone[1] = static_cast<uint8_t>(a.bone[1]), v.bone[2] = un(a.share), v.bone[3] = static_cast<uint8_t>(a.stuff);
    if (glm::dot(a.comb, a.comb) > 1e-8f) {
        const vec3 way = glm::normalize(a.comb);
        v.along[0] = sn(way.x), v.along[1] = sn(way.y), v.along[2] = sn(way.z);
    }
    v.strand[2] = un(a.bald);
    return v;
}

float Clay::Mass::dist(vec3 p) const {
    if (isBall) {
        const vec3 q = turn * (p - a) * per, r = q * per;
        const float k0 = glm::dot(q, q), k1 = glm::dot(r, r);
        return k1 < 1e-12f ? -std::min({b.x, b.y, b.z}) : (k0 - std::sqrt(k0)) / std::sqrt(k1);
    }
    const vec3 pa = p - a;
    const float t = std::clamp(glm::dot(pa, per), 0.0f, 1.0f);
    return glm::length(pa - (b - a) * t) - glm::mix(ra, rb, t);
}

void Clay::add(Mass m) {
    m.melt = melt_, m.color = color_, m.bone = bone_;
    m.per = m.isBall ? 1.0f / m.b : (m.b - m.a) / std::max(glm::dot(m.b - m.a, m.b - m.a), 1e-9f);
    all_.push_back(m);
    if (!mirror_) return;
    m.a.x = -m.a.x;
    if (m.isBall) {
        const mat3 flip(vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1));
        m.turn = flip * m.turn * flip;
    } else m.b.x = -m.b.x, m.per.x = -m.per.x;
    if (m.bone >= paired_) --m.bone;
    all_.push_back(m);
}

void Clay::ball(vec3 c, vec3 r, vec3 turn) {
    Mass m;
    m.a = c, m.b = r, m.isBall = true;
    mat4 t = glm::rotate(mat4(1), turn.z, vec3(0, 0, 1));
    t = glm::rotate(t, turn.y, vec3(0, 1, 0));
    t = glm::rotate(t, turn.x, vec3(1, 0, 0));
    m.turn = glm::transpose(mat3(t));
    add(m);
}
void Clay::limb(vec3 a, vec3 b, float ra, float rb) {
    Mass m;
    m.a = a, m.b = b, m.ra = ra, m.rb = rb;
    add(m);
}
void Clay::cutBall(vec3 c, vec3 r, vec3 turn) {
    const size_t n = all_.size();
    ball(c, r, turn);
    for (size_t i = n; i < all_.size(); ++i) all_[i].cut = true;
}
void Clay::cutLimb(vec3 a, vec3 b, float ra, float rb) {
    const size_t n = all_.size();
    limb(a, b, ra, rb);
    for (size_t i = n; i < all_.size(); ++i) all_[i].cut = true;
}
void Clay::both(const std::function<void()>& left) {
    mirror_ = true;
    left();
    mirror_ = false;
}

float Clay::dist(vec3 p) const {
    float d = 1e3f;
    for (const Mass& m : all_) {
        const float e = m.dist(p);
        d = m.cut ? -join(-d, e, m.melt) : join(d, e, m.melt);
    }
    return d;
}

void Clay::touch(vec3 p, Paint& out) const {
    std::array<std::pair<int, float>, 48> nearest;
    size_t bones = 0;
    vec3 sum(0);
    float weight = 1e-9f;
    for (const Mass& m : all_) {
        const float d = m.dist(p), w = std::exp(-(m.cut ? std::abs(d) : std::max(d, 0.0f)) / 0.0035f) * (m.cut ? 1.5f : 1.0f);
        sum += m.color * w;
        weight += w;
        if (m.cut) continue;
        size_t k = 0;
        while (k < bones && nearest[k].first != m.bone) ++k;
        if (k < bones) nearest[k].second = std::min(nearest[k].second, d);
        else if (bones < nearest.size()) nearest[bones++] = {m.bone, d};
    }
    if (weight > 1e-6f) out.color = sum / weight;
    int a = 0, b = 0;
    float da = 1e3f, db = 1e3f;
    for (size_t k = 0; k < bones; ++k) {
        const auto [id, d] = nearest[k];
        if (d < da) db = da, b = a, da = d, a = id;
        else if (d < db) db = d, b = id;
    }
    const float wb = std::exp(-(std::max(db, 0.0f) - std::max(da, 0.0f)) / supple_);
    out.bone[0] = a, out.bone[1] = db < 1e2f ? b : a;
    out.share = 1 / (1 + wb);
}

Clay Clay::near(vec3 c, float radius) const {
    Clay out = *this;
    float least = 1e3f;
    for (const Mass& m : all_) if (!m.cut) least = std::min(least, m.dist(c));
    out.all_.clear();
    for (const Mass& m : all_)
        if (m.dist(c) - radius * 2 < (m.cut ? 0.0f : std::max(least, 0.0f)) + m.melt + 0.020f) out.all_.push_back(m);       // it reaches as far as it melts, and distances to a ball are only guessed
    return out;
}

void cover(Skin& out, const Clay& clay, vec3 lo, vec3 hi, float cell, const Shape& shape, const Painter& paint) {
    const int B = cell > 0.007f ? 4 : 8;        // small blocks know fewer masses, but there are more of them
    const ivec3 blocks = ivec3(glm::ceil((hi - lo) / (cell * B))), n = blocks * B + 1;
    std::vector<float> grid(static_cast<size_t>(n.x) * static_cast<size_t>(n.y) * static_cast<size_t>(n.z), 1.0f);
    std::vector<uint8_t> known(grid.size(), 0);
    std::vector<int> live(static_cast<size_t>(blocks.x * blocks.y * blocks.z), -1);
    std::vector<Clay> parts;
    auto at = [&](int x, int y, int z) { return (static_cast<size_t>(z) * static_cast<size_t>(n.y) + static_cast<size_t>(y)) * static_cast<size_t>(n.x) + static_cast<size_t>(x); };
    auto point = [&](int x, int y, int z) { return lo + vec3(x, y, z) * cell; };
    const float reach = cell * B * 0.87f;
    // Only blocks near the surface are looked at closely, each with only the masses around it.
    for (int bz = 0; bz < blocks.z; ++bz)
        for (int by = 0; by < blocks.y; ++by)
            for (int bx = 0; bx < blocks.x; ++bx) {
                const vec3 c = point(bx * B + B / 2, by * B + B / 2, bz * B + B / 2);
                const float body = clay.dist(c), d = shape ? shape(c, body) : body;
                const bool busy = std::abs(d) < reach * 1.5f + 0.012f;
                if (!busy && d >= 0) continue;
                Clay part;
                if (busy) part = clay.near(c, reach);
                auto value = [&](vec3 p) { const float e = part.dist(p); return shape ? shape(p, e) : e; };
                const int H = B / 2;
                for (int half = 0; half < 8; ++half) {      // and of those only the eighths that are near it too
                    const ivec3 from(bx * B + (half & 1) * H, by * B + (half >> 1 & 1) * H, bz * B + (half >> 2) * H);
                    float all = -1;
                    bool fine = busy;
                    if (busy) all = value(point(from.x + H / 2, from.y + H / 2, from.z + H / 2)), fine = std::abs(all) < cell * H * 1.3f + 0.012f;
                    for (int z = from.z; z <= from.z + H; ++z)
                        for (int y = from.y; y <= from.y + H; ++y)
                            for (int x = from.x; x <= from.x + H; ++x) {
                                const size_t k = at(x, y, z);
                                if (known[k]) continue;
                                if (fine) grid[k] = value(point(x, y, z)), known[k] = 1;
                                else grid[k] = all;
                            }
                }
                if (busy) {
                    live[static_cast<size_t>((bz * blocks.y + by) * blocks.x + bx)] = static_cast<int>(parts.size());
                    parts.push_back(std::move(part));
                }
            }

    constexpr uint32_t kNone = ~0u;
    std::vector<uint32_t> vertex(grid.size(), kNone);
    std::vector<size_t> found;
    for (int bz = 0; bz < blocks.z; ++bz)
        for (int by = 0; by < blocks.y; ++by)
            for (int bx = 0; bx < blocks.x; ++bx) {
                const int which = live[static_cast<size_t>((bz * blocks.y + by) * blocks.x + bx)];
                if (which < 0) continue;
                const Clay& part = parts[static_cast<size_t>(which)];
                auto f = [&](vec3 p) { const float e = part.dist(p); return shape ? shape(p, e) : e; };
                auto slope = [&](vec3 p, float h) {      // four looks from the corners of a tetrahedron: the way out, and how far it is
                    const float a = f(p + vec3(h, -h, -h)), b = f(p + vec3(-h, -h, h)), c = f(p + vec3(-h, h, -h)), d = f(p + vec3(h, h, h));
                    return vec4(vec3(a - b - c + d, -a - b + c + d, -a + b - c + d) / (4 * h), (a + b + c + d) * 0.25f);
                };
                for (int z = bz * B; z < bz * B + B; ++z)
                    for (int y = by * B; y < by * B + B; ++y)
                        for (int x = bx * B; x < bx * B + B; ++x) {
                            float g[8];
                            int inside = 0;
                            for (int k = 0; k < 8; ++k) inside += (g[k] = grid[at(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2))]) < 0;
                            if (inside == 0 || inside == 8) continue;
                            vec3 sum(0);
                            int cuts = 0;
                            for (int a = 0; a < 8; ++a)
                                for (int bit : {1, 2, 4}) {
                                    const int b = a | bit;
                                    if (b == a || (g[a] < 0) == (g[b] < 0)) continue;
                                    const float t = g[a] / (g[a] - g[b]);
                                    const vec3 pa(a & 1, a >> 1 & 1, a >> 2), pb(b & 1, b >> 1 & 1, b >> 2);
                                    sum += glm::mix(pa, pb, t);
                                    ++cuts;
                                }
                            vec3 p = point(x, y, z) + sum / static_cast<float>(cuts) * cell;
                            const vec3 home = p;
                            const vec4 s = slope(p, cell * 0.22f);          // settle exactly onto the surface
                            p -= vec3(s) * s.w / std::max(glm::dot(vec3(s), vec3(s)), 0.05f);
                            if (glm::distance(p, home) > cell) p = home;
                            vec3 normal = slope(p, cell * 0.22f);
                            normal = glm::length(normal) > 1e-5f ? glm::normalize(normal) : vec3(0, 1, 0);
                            float open = 1;
                            for (const float h : {0.006f, 0.014f, 0.030f}) open -= 0.36f * std::clamp((h - f(p + normal * h)) / h, 0.0f, 1.0f);
                            Paint a;
                            part.touch(p, a);
                            if (paint) paint(p, normal, a);
                            vertex[at(x, y, z)] = static_cast<uint32_t>(out.v.size());
                            found.push_back(at(x, y, z));
                            out.v.push_back(pack(p, normal, a, open));
                        }
            }

    const ivec3 step[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    std::sort(found.begin(), found.end());
    for (const size_t key : found) {        // a quad across every edge that pierces the surface
        const uint32_t first = vertex[key];
        const int x = static_cast<int>(key % static_cast<size_t>(n.x)), y = static_cast<int>(key / static_cast<size_t>(n.x) % static_cast<size_t>(n.y)),
                  z = static_cast<int>(key / (static_cast<size_t>(n.x) * static_cast<size_t>(n.y)));
        for (int axis = 0; axis < 3; ++axis) {
            const ivec3 u = step[(axis + 1) % 3], w = step[(axis + 2) % 3], e = step[axis], c(x, y, z);
            const bool a = grid[at(x, y, z)] < 0, b = grid[at(x + e.x, y + e.y, z + e.z)] < 0;
            if (a == b || glm::any(glm::lessThan(c - u - w, ivec3(0)))) continue;
            auto id = [&](ivec3 q) { const uint32_t v = vertex[at(q.x, q.y, q.z)]; return v == kNone ? -1 : static_cast<int64_t>(v); };
            const int64_t q[4] = {static_cast<int64_t>(first), id(c - u), id(c - u - w), id(c - w)};
            if (q[1] < 0 || q[2] < 0 || q[3] < 0) continue;
            const std::array<int, 6> order = a ? std::array{0, 1, 2, 0, 2, 3} : std::array{0, 2, 1, 0, 3, 2};
            for (int k : order) out.i.push_back(static_cast<uint32_t>(q[k]));
        }
    }
}

void addLock(Skin& out, const Lock& l, const Painter& paint, float soft) {
    const size_t n = l.spine.size();
    const auto S = static_cast<uint32_t>(l.sides), base = static_cast<uint32_t>(out.v.size());
    const vec3 flat = glm::normalize(l.lie);
    vec3 last(0);
    const vec3 r0 = l.spine[0];
    const uint32_t which = l.which ? l.which : static_cast<uint32_t>(std::abs(r0.x * 91000)) + static_cast<uint32_t>(std::abs(r0.y * 57000)) * 3 + static_cast<uint32_t>(std::abs(r0.z * 77000)) * 7;
    for (size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n - 1);
        const vec3 dir = glm::normalize(l.spine[std::min(i + 1, n - 1)] - l.spine[i ? i - 1 : 0]);
        vec3 side = glm::cross(dir, flat);
        if (glm::length(side) < 0.3f && last != vec3(0)) side = last - dir * glm::dot(last, dir);      // running along `lie`: keep going as before
        if (glm::length(side) < 1e-3f) side = glm::cross(dir, vec3(0.3f, 1, 0.2f));
        last = side = glm::normalize(side);
        const vec3 up = glm::cross(side, dir);
        const float w = !l.widths.empty() ? l.widths[i] : l.width * glm::mix(std::pow(std::max(1 - t, 0.0f), 0.80f) * (0.72f + 1.1f * t), 1.0f, l.blunt) * (l.blunt < 1 ? std::min(1.0f, 0.10f + 3.6f * t) : 1.0f);
        for (uint32_t s = 0; s < S; ++s) {
            const float a = 6.2831853f * static_cast<float>(s) / static_cast<float>(S) + 1.5707963f;
            const vec3 out_ = side * std::cos(a) + up * std::sin(a) * l.thick;
            const vec3 own = glm::normalize(side * std::cos(a) * l.thick + up * std::sin(a));
            Paint p;
            p.color = glm::mix(l.root, l.tip, t) * (!l.widths.empty() ? 1.0f : std::sin(a) > 0.9f ? 1.12f : std::sin(a) < -0.2f ? 0.55f : s % 2 ? 0.84f : 0.96f);
            const vec3 at = l.spine[i] + out_ * w;
            p.ink = 0.5f;
            if (paint) paint(at, own, p);
            if (l.widths.empty()) p.comb = dir;
            SkinVertex v = pack(at, glm::normalize(glm::mix(own, flat, soft)), p, !l.widths.empty() ? 1.0f : glm::mix(0.45f, 1.0f, std::min(1.0f, t * 1.8f)));
            v.along[3] = sn(std::cos(a)), v.strand[0] = un(t), v.strand[1] = un(hash01(which));
            out.v.push_back(v);
        }
    }
    for (uint32_t i = 0; i + 1 < n; ++i)
        for (uint32_t s = 0; s < S; ++s) {
            const uint32_t a = base + i * S + s, b = base + i * S + (s + 1) % S, c = b + S, d = a + S;
            for (uint32_t k : {a, c, b, a, d, c}) out.i.push_back(k);
        }
    for (uint32_t s = 2; s < S; ++s) for (uint32_t k : {base, base + s - 1, base + s}) out.i.push_back(k);
}

std::vector<Spot> scatter(const Skin& s, size_t firstIndex, size_t count, uint32_t seed) {
    std::vector<float> sum;
    float area = 0;
    for (size_t i = firstIndex; i + 2 < s.i.size(); i += 3) {
        const vec3 a = s.v[s.i[i]].pos, b = s.v[s.i[i + 1]].pos, c = s.v[s.i[i + 2]].pos;
        sum.push_back(area += glm::length(glm::cross(b - a, c - a)));
    }
    std::vector<Spot> spots;
    if (sum.empty()) return spots;
    for (size_t k = 0; k < count; ++k) {
        const auto h = seed * 7919u + static_cast<uint32_t>(k) * 3u;
        const float pick = (static_cast<float>(k) + hash01(h)) / static_cast<float>(count) * area;
        const size_t t = std::min(static_cast<size_t>(std::lower_bound(sum.begin(), sum.end(), pick) - sum.begin()), sum.size() - 1);
        float u = hash01(h + 1), v = hash01(h + 2);
        if (u + v > 1) u = 1 - u, v = 1 - v;
        const SkinVertex &a = s.v[s.i[firstIndex + t * 3]], &b = s.v[s.i[firstIndex + t * 3 + 1]], &c = s.v[s.i[firstIndex + t * 3 + 2]];
        spots.push_back({a.pos * (1 - u - v) + b.pos * u + c.pos * v, glm::normalize(vec3(a.normal[0], a.normal[1], a.normal[2])), a});
    }
    return spots;
}

}  // namespace engine
