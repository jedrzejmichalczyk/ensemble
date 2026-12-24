// Letters as somebody would have painted them who had never seen one: a finger dipped in ochre, a few strokes each.
// Nobody wrote anything for another forty thousand years, but these are the hands that could have.
#include <algorithm>
#include <cmath>
#include <vector>
#include "engine/mesh.h"
#include "engine/ui.h"

namespace engine {
using glm::vec2, glm::vec4;

namespace {
struct Letter {
    float wide;
    std::vector<std::vector<vec2>> strokes;     // y down, 0 the top of the letter and 1 its foot
};

const Letter& letter(char c) {
    static const Letter none{0.32f, {}};
    static const std::vector<Letter> latin = {
        {0.66f, {{{0.02f, 1.02f}, {0.20f, 0.45f}, {0.33f, -0.02f}}, {{0.31f, 0.0f}, {0.47f, 0.52f}, {0.66f, 1.0f}}, {{0.10f, 0.66f}, {0.57f, 0.62f}}}},                                   // A
        {0.54f, {{{0.06f, -0.02f}, {0.04f, 0.5f}, {0.05f, 1.02f}}, {{0.04f, 0.03f}, {0.40f, 0.12f}, {0.38f, 0.33f}, {0.08f, 0.47f}}, {{0.08f, 0.47f}, {0.52f, 0.62f}, {0.48f, 0.88f}, {0.04f, 0.98f}}}},
        {0.58f, {{{0.56f, 0.13f}, {0.34f, -0.01f}, {0.08f, 0.24f}, {0.03f, 0.58f}, {0.20f, 0.95f}, {0.42f, 1.0f}, {0.58f, 0.84f}}}},
        {0.60f, {{{0.06f, -0.02f}, {0.03f, 0.5f}, {0.06f, 1.02f}}, {{0.04f, 0.02f}, {0.42f, 0.16f}, {0.57f, 0.50f}, {0.42f, 0.86f}, {0.05f, 0.99f}}}},
        {0.52f, {{{0.07f, -0.01f}, {0.03f, 0.52f}, {0.05f, 1.02f}}, {{0.05f, 0.04f}, {0.51f, 0.00f}}, {{0.05f, 0.50f}, {0.42f, 0.46f}}, {{0.04f, 0.98f}, {0.53f, 0.95f}}}},                  // E
        {0.50f, {{{0.07f, -0.01f}, {0.04f, 0.52f}, {0.04f, 1.03f}}, {{0.05f, 0.04f}, {0.51f, 0.01f}}, {{0.05f, 0.50f}, {0.40f, 0.47f}}}},
        {0.62f, {{{0.56f, 0.14f}, {0.34f, -0.01f}, {0.08f, 0.24f}, {0.03f, 0.58f}, {0.20f, 0.95f}, {0.42f, 1.0f}, {0.57f, 0.84f}, {0.58f, 0.58f}}, {{0.60f, 0.57f}, {0.36f, 0.58f}}}},
        {0.60f, {{{0.05f, -0.02f}, {0.04f, 0.5f}, {0.03f, 1.02f}}, {{0.57f, -0.01f}, {0.56f, 0.5f}, {0.59f, 1.02f}}, {{0.04f, 0.52f}, {0.57f, 0.47f}}}},
        {0.14f, {{{0.08f, -0.02f}, {0.05f, 0.5f}, {0.08f, 1.02f}}}},                                                                                                                      // I
        {0.42f, {{{0.36f, -0.02f}, {0.38f, 0.6f}, {0.30f, 0.94f}, {0.14f, 1.0f}, {0.02f, 0.84f}}}},
        {0.58f, {{{0.06f, -0.02f}, {0.04f, 0.5f}, {0.05f, 1.02f}}, {{0.52f, 0.0f}, {0.30f, 0.30f}, {0.07f, 0.52f}}, {{0.14f, 0.47f}, {0.36f, 0.70f}, {0.58f, 1.02f}}}},
        {0.48f, {{{0.07f, -0.02f}, {0.04f, 0.5f}, {0.05f, 1.0f}}, {{0.04f, 0.98f}, {0.50f, 0.95f}}}},
        {0.78f, {{{0.04f, 1.02f}, {0.09f, 0.45f}, {0.12f, -0.01f}}, {{0.12f, 0.0f}, {0.26f, 0.36f}, {0.40f, 0.66f}}, {{0.40f, 0.66f}, {0.54f, 0.34f}, {0.66f, -0.01f}}, {{0.66f, 0.0f}, {0.71f, 0.5f}, {0.76f, 1.02f}}}},
        {0.62f, {{{0.05f, 1.02f}, {0.04f, 0.5f}, {0.07f, -0.02f}}, {{0.07f, 0.01f}, {0.32f, 0.50f}, {0.57f, 1.0f}}, {{0.58f, 1.0f}, {0.56f, 0.5f}, {0.59f, -0.02f}}}},                          // N
        {0.66f, {{{0.36f, 0.0f}, {0.10f, 0.18f}, {0.03f, 0.54f}, {0.18f, 0.93f}, {0.40f, 0.99f}, {0.60f, 0.76f}, {0.62f, 0.38f}, {0.48f, 0.06f}, {0.32f, 0.01f}}}},
        {0.52f, {{{0.06f, -0.02f}, {0.04f, 0.5f}, {0.05f, 1.03f}}, {{0.04f, 0.03f}, {0.44f, 0.12f}, {0.48f, 0.38f}, {0.06f, 0.56f}}}},
        {0.68f, {{{0.36f, 0.0f}, {0.10f, 0.18f}, {0.03f, 0.54f}, {0.18f, 0.93f}, {0.40f, 0.99f}, {0.60f, 0.76f}, {0.62f, 0.38f}, {0.48f, 0.06f}, {0.32f, 0.01f}}, {{0.40f, 0.72f}, {0.68f, 1.08f}}}},
        {0.56f, {{{0.06f, -0.02f}, {0.04f, 0.5f}, {0.05f, 1.03f}}, {{0.04f, 0.03f}, {0.44f, 0.12f}, {0.46f, 0.34f}, {0.07f, 0.51f}}, {{0.18f, 0.48f}, {0.38f, 0.74f}, {0.57f, 1.02f}}}},
        {0.54f, {{{0.51f, 0.12f}, {0.30f, -0.01f}, {0.07f, 0.17f}, {0.18f, 0.41f}, {0.44f, 0.57f}, {0.50f, 0.82f}, {0.27f, 1.0f}, {0.02f, 0.88f}}}},                                          // S
        {0.58f, {{{0.00f, 0.05f}, {0.58f, 0.01f}}, {{0.30f, 0.03f}, {0.28f, 0.5f}, {0.29f, 1.03f}}}},
        {0.60f, {{{0.05f, -0.02f}, {0.04f, 0.55f}, {0.16f, 0.94f}, {0.36f, 0.99f}, {0.53f, 0.78f}, {0.57f, 0.4f}, {0.56f, -0.02f}}}},
        {0.62f, {{{0.01f, -0.02f}, {0.16f, 0.50f}, {0.32f, 1.01f}}, {{0.32f, 1.0f}, {0.46f, 0.5f}, {0.62f, -0.02f}}}},
        {0.88f, {{{0.02f, -0.02f}, {0.12f, 0.50f}, {0.24f, 1.0f}}, {{0.24f, 1.0f}, {0.36f, 0.62f}, {0.44f, 0.24f}}, {{0.44f, 0.24f}, {0.54f, 0.62f}, {0.66f, 1.0f}}, {{0.66f, 1.0f}, {0.76f, 0.5f}, {0.88f, -0.02f}}}},
        {0.60f, {{{0.03f, -0.02f}, {0.30f, 0.48f}, {0.60f, 1.02f}}, {{0.56f, -0.01f}, {0.30f, 0.50f}, {0.01f, 1.02f}}}},
        {0.58f, {{{0.01f, -0.02f}, {0.14f, 0.28f}, {0.29f, 0.50f}}, {{0.58f, -0.02f}, {0.36f, 0.44f}, {0.18f, 1.02f}}}},
        {0.56f, {{{0.03f, 0.04f}, {0.54f, 0.01f}, {0.30f, 0.46f}, {0.02f, 0.98f}, {0.56f, 0.95f}}}}};
    static const std::vector<Letter> digits = {
        {0.58f, {{{0.32f, 0.0f}, {0.08f, 0.2f}, {0.04f, 0.6f}, {0.22f, 0.98f}, {0.46f, 0.88f}, {0.54f, 0.44f}, {0.42f, 0.06f}, {0.28f, 0.01f}}}},
        {0.26f, {{{0.02f, 0.16f}, {0.18f, -0.02f}, {0.17f, 0.5f}, {0.18f, 1.02f}}}},
        {0.52f, {{{0.04f, 0.18f}, {0.24f, -0.01f}, {0.46f, 0.16f}, {0.36f, 0.50f}, {0.03f, 0.98f}, {0.52f, 0.96f}}}},
        {0.50f, {{{0.04f, 0.06f}, {0.32f, 0.0f}, {0.44f, 0.2f}, {0.20f, 0.45f}, {0.47f, 0.68f}, {0.30f, 0.98f}, {0.02f, 0.90f}}}},
        {0.54f, {{{0.34f, -0.02f}, {0.16f, 0.36f}, {0.02f, 0.66f}, {0.54f, 0.62f}}, {{0.40f, 0.36f}, {0.38f, 1.02f}}}},
        {0.50f, {{{0.46f, 0.02f}, {0.10f, 0.04f}, {0.07f, 0.44f}, {0.38f, 0.46f}, {0.46f, 0.76f}, {0.26f, 0.99f}, {0.02f, 0.90f}}}},
        {0.52f, {{{0.42f, 0.0f}, {0.14f, 0.30f}, {0.04f, 0.70f}, {0.22f, 0.99f}, {0.46f, 0.84f}, {0.40f, 0.54f}, {0.10f, 0.58f}}}},
        {0.50f, {{{0.02f, 0.04f}, {0.50f, 0.01f}, {0.30f, 0.46f}, {0.16f, 1.02f}}}},
        {0.52f, {{{0.28f, 0.0f}, {0.07f, 0.16f}, {0.20f, 0.42f}, {0.46f, 0.68f}, {0.36f, 0.96f}, {0.12f, 0.96f}, {0.04f, 0.72f}, {0.32f, 0.44f}, {0.44f, 0.18f}, {0.28f, 0.0f}}}},
        {0.52f, {{{0.45f, 0.42f}, {0.16f, 0.48f}, {0.05f, 0.20f}, {0.24f, 0.0f}, {0.46f, 0.12f}, {0.44f, 0.56f}, {0.28f, 1.02f}}}}};
    static const Letter comma{0.14f, {{{0.08f, 0.94f}, {0.03f, 1.16f}}}}, dot{0.14f, {{{0.06f, 0.97f}, {0.07f, 0.98f}}}}, tick{0.12f, {{{0.08f, -0.03f}, {0.04f, 0.18f}}}}, dash{0.36f, {{{0.03f, 0.55f}, {0.33f, 0.53f}}}};
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return latin[static_cast<size_t>(c - 'A')];
    if (c >= '0' && c <= '9') return digits[static_cast<size_t>(c - '0')];
    return c == ',' ? comma : c == '.' ? dot : c == '\'' ? tick : c == '-' ? dash : none;
}
constexpr float kGap = 0.20f;
}  // namespace

void Ui::stroke(vec2 a, vec2 b, float ra, float rb, vec4 color) {
    const vec2 d = b - a;
    const float len = std::max(glm::length(d), 1e-3f), m = std::max(ra, rb) * 1.6f + 2;
    const vec2 u = d / len, v(-u.y, u.x);
    auto at = [&](float x, float y) { return UiVertex{a + u * x + v * y, {x, y}, color, {UiStroke, ra, len, rb}}; };
    const UiVertex q[4] = {at(-m, -m), at(len + m, -m), at(len + m, m), at(-m, m)};
    for (int i : {0, 1, 2, 0, 2, 3}) verts_.push_back(q[i]);
}

float Ui::painted(std::string_view s, vec2 pos, float px, vec4 color, float weight) {
    uint32_t n = 0;
    for (const char c : s) {
        const Letter& l = letter(c);
        const uint32_t h = static_cast<uint32_t>(c) * 131 + ++n * 17;
        const float r = px * 0.068f * weight, tilt = (hash01(h) - 0.5f) * 0.05f, drop = (hash01(h + 1) - 0.5f) * 0.05f;
        for (const auto& line : l.strokes) {
            // through the points without a corner, pressed hard where the finger lands and lighter as it leaves
            const int parts = static_cast<int>(line.size()) - 1;
            const int cuts = parts > 1 ? 5 : 1, total = parts * cuts;
            auto p = [&](int i) { return line[static_cast<size_t>(std::clamp(i, 0, parts))]; };
            auto on = [&](int i) {
                const int k = std::min(i / cuts, parts - 1);
                const float t = static_cast<float>(i - k * cuts) / static_cast<float>(cuts);
                const vec2 p0 = p(k - 1), p1 = p(k), p2 = p(k + 1), p3 = p(k + 2);
                const vec2 q = 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
                return pos + vec2(q.x + tilt * (1 - q.y), q.y - 1 + drop) * px;
            };
            auto thick = [&](int i) { return r * glm::mix(1.12f, 0.80f, static_cast<float>(i) / static_cast<float>(total)); };
            for (int i = 0; i < total; ++i) stroke(on(i), on(i + 1), thick(i), thick(i + 1), color);
        }
        pos.x += (l.wide + kGap) * px;
    }
    return pos.x - kGap * px;
}

float Ui::paintedWidth(std::string_view s, float px) const {
    float w = 0;
    for (const char c : s) w += letter(c).wide + kGap;
    return std::max(w - kGap, 0.0f) * px;
}

}  // namespace engine
