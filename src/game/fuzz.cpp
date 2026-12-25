#include "game/fuzz.h"
#include <algorithm>
#include <cmath>
#include "engine/mesh.h"
#include "game/figure.h"

namespace game {
using engine::SkinVertex, engine::hash01;
using glm::vec3;

namespace {
struct Coat { float many /* on a square of one by one */, length, thick, lift, wild, solid; };
Coat coatOf(int stuff) {
    switch (static_cast<Stuff>(stuff)) {
        case Stuff::Hair: return {9000, 0.0110f, 0.0010f, 0.035f, 0.075f, 0.50f};
        case Stuff::Fur: return {13000, 0.0115f, 0.0011f, 0.42f, 0.36f, 0.60f};
        case Stuff::Pelt: return {9000, 0.0085f, 0.0013f, 0.26f, 0.22f, 0.50f};
        case Stuff::Shag: return {12000, 0.0240f, 0.0017f, 0.22f, 0.24f, 0.60f};
        default: return {};
    }
}
vec3 of(const int8_t* n) { return vec3(n[0], n[1], n[2]) / 127.0f; }
int8_t signedByte(float v) { return static_cast<int8_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127)); }
uint8_t byte(float v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); }
}  // namespace

std::vector<SkinVertex> growFuzz(const engine::Skin& s, uint32_t seed) {
    std::vector<SkinVertex> out;
    std::vector<vec3> wet;                      // eyes and noses: hair grows short round those, and none over them
    for (const SkinVertex& v : s.v) if (v.bone[3] == static_cast<int>(Stuff::Wet)) wet.push_back(v.pos);
    uint32_t h = seed * 7919u + 13;
    for (size_t i = 0; i + 2 < s.i.size(); i += 3) {
        const SkinVertex* v[3] = {&s.v[s.i[i]], &s.v[s.i[i + 1]], &s.v[s.i[i + 2]]};
        Coat coat = coatOf(v[0]->bone[3]);
        const auto [least, most] = std::minmax({v[0]->strand[2], v[1]->strand[2], v[2]->strand[2]});
        const bool brow = v[0]->bone[3] == static_cast<int>(Stuff::Hair) && most - least > 12;     // where the scalp gives way to the forehead: fine short hair, well out onto the skin
        if (brow) coat = {90000, 0.0085f, 0.0006f, 0.02f, 0.10f, 0.80f};
        if (coat.many <= 0 || v[1]->bone[3] != v[0]->bone[3] || v[2]->bone[3] != v[0]->bone[3]) continue;
        const float area = 0.5f * glm::length(glm::cross(v[1]->pos - v[0]->pos, v[2]->pos - v[0]->pos));
        const float want = area * coat.many;
        for (int k = static_cast<int>(want + hash01(h++)); k > 0; --k, h += 11) {
            float a = hash01(h), b = hash01(h + 1);
            if (a + b > 1) a = 1 - a, b = 1 - b;
            const float share[3] = {1 - a - b, a, b};
            const SkinVertex& near = *v[share[1] > share[0] ? share[2] > share[1] ? 2 : 1 : share[2] > share[0] ? 2 : 0];
            vec3 pos(0), n(0), along(0), color(0);
            float open = 0, bald = 0;
            for (int j = 0; j < 3; ++j) {
                pos += v[j]->pos * share[j], n += of(v[j]->normal) * share[j], along += of(v[j]->along) * share[j];
                color += vec3(v[j]->color[0], v[j]->color[1], v[j]->color[2]) / 255.0f * share[j], open += v[j]->color[3] / 255.0f * share[j], bald += v[j]->strand[2] / 255.0f * share[j];
            }
            if (open < 0.22f || (bald > 0.4f && !brow) || glm::dot(n, n) < 1e-4f) continue;        // in the depth of the fur nobody sees them
            float bare = 1;
            for (const vec3& q : wet) bare = std::min(bare, glm::dot(q - pos, q - pos));
            bare = std::sqrt(bare);
            if (bare < 0.016f) continue;
            n = glm::normalize(n);
            if (glm::dot(along, along) < 0.05f) along = vec3(0, -0.6f, -0.45f) - n * glm::dot(vec3(0, -0.6f, -0.45f), n) + vec3(0, -0.02f, 0);       // combed back and down
            const vec3 wild = (vec3(hash01(h + 2), hash01(h + 3), hash01(h + 4)) - 0.5f) * 2.0f;
            const vec3 way = glm::normalize(glm::normalize(along) + n * coat.lift * (0.4f + 1.2f * hash01(h + 5)) + wild * coat.wild);
            const float len = coat.length * (0.55f + 0.9f * hash01(h + 6)) * std::clamp(bare * 6.0f, 0.22f, 1.0f), tone = 0.78f + 0.62f * hash01(h + 7) * hash01(h + 8);
            SkinVertex o = near;
            o.pos = pos + way * len * (near.strand[0] ? 0.15f : 0.8f);       // from the skin its root, from a lock anywhere
            if (brow) o.pos -= glm::normalize(along) * (along.y > -0.3f ? 0.0075f : 0.0f) * hash01(h + 10) - n * 0.0006f;
            for (int j = 0; j < 3; ++j) o.normal[j] = signedByte(n[j]), o.along[j] = signedByte(way[j]), o.color[j] = byte(color[j] * tone * 1.06f);
            o.color[3] = byte(open);
            o.normal[3] = signedByte(len / kHairLong), o.along[3] = signedByte(hash01(h + 9) * 2 - 1);
            o.strand[0] = byte(coat.thick * (0.7f + 0.7f * hash01(h + 10)) / kHairThick), o.strand[1] = byte(hash01(h + 9)), o.strand[2] = byte(coat.solid * (0.6f + 0.4f * open));
            out.push_back(o);
        }
    }
    for (size_t i = out.size(); i > 1; --i) std::swap(out[i - 1], out[std::min(static_cast<size_t>(hash01(h++) * static_cast<float>(i)), i - 1)]);      // in no order at all
    return out;
}

}  // namespace game
