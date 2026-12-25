// Cave paintings as code. Every picture is a list of tapered strokes (and a few filled patches) on a
// 100 x 100 field, y down, merged by a smooth union and then roughened like pigment rubbed into rock.
#include "engine/glyphs.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <glm/glm.hpp>

namespace engine {
namespace {
using glm::vec2;

struct Prim {
    std::vector<vec2> pts;  // two ends of a stroke, or the corners of a patch
    float r0 = 0, r1 = 0;
    bool patch = false, cut = false;
};

struct Art {
    std::vector<Prim> prims;
    float soft = 2.2f;  // smooth union radius

    void s(float x0, float y0, float x1, float y1, float r0, float r1, bool cut = false) { prims.push_back({{{x0, y0}, {x1, y1}}, r0, r1, false, cut}); }
    void dot(float x, float y, float r) { s(x, y, x, y, r, r); }
    void hole(float x, float y, float r) { s(x, y, x, y, r, r, true); }
    // A stroke through several points that thins (or swells) from r0 to r1 along its length.
    void line(std::initializer_list<vec2> p, float r0, float r1, bool cut = false) {
        const std::vector<vec2> v(p);
        float total = 0, run = 0;
        for (size_t i = 1; i < v.size(); ++i) total += glm::distance(v[i - 1], v[i]);
        for (size_t i = 1; i < v.size(); ++i) {
            const float len = glm::distance(v[i - 1], v[i]);
            s(v[i - 1].x, v[i - 1].y, v[i].x, v[i].y, glm::mix(r0, r1, run / total), glm::mix(r0, r1, (run + len) / total), cut);
            run += len;
        }
    }
    void fill(std::initializer_list<vec2> p, float round = 1.5f) { prims.push_back({p, round, 0, true, false}); }
    void slit(std::initializer_list<vec2> p, float r = 1.7f) { line(p, r, r, true); }

    // A running stick person: head, neck-to-hip, then two arms and two legs as three-point lines.
    void person(vec2 head, float headR, vec2 neck, vec2 hip, std::initializer_list<vec2> armA, std::initializer_list<vec2> armB,
                std::initializer_list<vec2> legA, std::initializer_list<vec2> legB, float w) {
        dot(head.x, head.y, headR);
        line({head, neck}, w * 0.8f, w * 0.8f);
        s(neck.x, neck.y, hip.x, hip.y, w * 1.35f, w);
        line(armA, w * 0.85f, w * 0.5f);
        line(armB, w * 0.85f, w * 0.5f);
        line(legA, w * 1.1f, w * 0.55f);
        line(legB, w * 1.1f, w * 0.55f);
    }
    void spear(vec2 butt, vec2 tip, float w) {
        const vec2 d = glm::normalize(tip - butt), n(-d.y, d.x);
        s(butt.x, butt.y, tip.x, tip.y, w * 0.8f, w);
        const vec2 base = tip - d * w * 2.0f, point = tip + d * w * 4.5f;
        fill({base + n * w * 2.4f, point, base - n * w * 2.4f}, 0.6f);
    }
    void hand(float cx, float cy, float k) {
        auto at = [&](float x, float y) { return vec2(cx + x * k, cy + y * k); };
        auto finger = [&](vec2 a, vec2 b, float r) { s(a.x, a.y, b.x, b.y, r * k, r * 0.82f * k); };
        fill({at(-17, 4), at(-13, -6), at(14, -7), at(18, 6), at(11, 27), at(-10, 28)}, 5 * k);
        finger(at(-13, -2), at(-23, -28), 5.8f);
        finger(at(-4, -6), at(-6, -40), 6.0f);
        finger(at(6, -6), at(11, -38), 6.0f);
        finger(at(14, -1), at(27, -25), 5.4f);
        finger(at(-11, 15), at(-33, 0), 7.2f);
    }
};

Art paint(int glyph) {
    Art a;
    switch (glyph) {
        case GlFood:  // berries on a sprig
            a.soft = 0.5f;
            a.dot(30, 63, 15);
            a.dot(62, 74, 15);
            a.dot(63, 43, 14);
            a.line({{38, 49}, {47, 27}, {53, 9}}, 2.6f, 2.6f);
            a.line({{47, 27}, {61, 30}}, 2.4f, 2.4f);
            a.line({{46, 30}, {55, 66}}, 2.0f, 2.0f);
            a.fill({{52, 14}, {70, 6}, {88, 10}, {73, 20}}, 2);
            a.hole(25, 58, 3.5f);
            a.hole(58, 39, 3.5f);
            a.hole(57, 70, 3.5f);
            break;
        case GlRaw:  // a haunch on the bone
            a.s(36, 38, 57, 58, 25, 13);
            a.s(55, 57, 79, 79, 6.5f, 6);
            a.dot(85, 77, 8);
            a.dot(77, 86, 8);
            a.slit({{26, 36}, {33, 27}, {44, 27}}, 2.6f);
            a.slit({{37, 45}, {48, 46}}, 2.2f);
            break;
        case GlWood:  // two split logs
            a.soft = 0.6f;
            a.s(24, 48, 80, 22, 13, 13);
            a.s(22, 80, 80, 58, 14, 14);
            a.hole(24, 48, 7);
            a.hole(22, 80, 7.5f);
            a.dot(24, 48, 3);
            a.dot(22, 80, 3);
            a.slit({{44, 40}, {66, 30}}, 1.4f);
            a.slit({{46, 72}, {70, 63}}, 1.4f);
            break;
        case GlStone:  // a knapped flint core
            a.fill({{13, 70}, {26, 36}, {54, 16}, {77, 34}, {89, 66}, {70, 84}, {32, 85}}, 3);
            a.slit({{26, 38}, {48, 50}, {54, 18}}, 2);
            a.slit({{48, 50}, {60, 82}}, 2);
            a.slit({{48, 50}, {77, 36}}, 2);
            break;
        case GlPeople:  // two grown ones and a child
            a.soft = 0.8f;
            a.person({24, 17}, 9, {25, 30}, {25, 55}, {{25, 33}, {12, 45}, {9, 57}}, {{25, 33}, {37, 46}, {46, 55}}, {{25, 55}, {18, 72}, {13, 90}},
                     {{25, 55}, {33, 72}, {36, 90}}, 4.6f);
            a.person({72, 14}, 9.5f, {71, 27}, {71, 54}, {{71, 30}, {84, 42}, {89, 55}}, {{71, 30}, {60, 45}, {50, 55}}, {{71, 54}, {63, 72}, {60, 90}},
                     {{71, 54}, {80, 72}, {87, 89}}, 4.8f);
            a.person({48, 47}, 7.5f, {48, 57}, {48, 71}, {{48, 59}, {46, 55}}, {{48, 59}, {50, 55}}, {{48, 71}, {43, 90}}, {{48, 71}, {55, 90}}, 3.6f);
            break;
        case GlSun:
            a.dot(50, 50, 20);
            for (int i = 0; i < 10; ++i) {
                const float t = static_cast<float>(i) * 0.6283f + 0.2f;
                a.s(50 + 30 * std::cos(t), 50 + 30 * std::sin(t), 50 + 43 * std::cos(t), 50 + 43 * std::sin(t), 4.8f, 2.2f);
            }
            a.hole(50, 50, 7);
            a.dot(50, 50, 3);
            break;
        case GlMoon:
            a.dot(48, 50, 37);
            a.hole(66, 39, 31);
            break;
        case GlSnow:
            a.soft = 1;
            for (int i = 0; i < 6; ++i) {
                const float t = static_cast<float>(i) * 1.0472f + 0.5236f;
                const vec2 d(std::cos(t), std::sin(t)), n(-d.y, d.x), c(50, 50), m = c + d * 26.0f;
                a.s(c.x, c.y, c.x + d.x * 42, c.y + d.y * 42, 4.6f, 3.4f);
                for (float side : {1.0f, -1.0f}) {
                    const vec2 e = m + d * 10.0f + n * side * 11.0f;
                    a.s(m.x, m.y, e.x, e.y, 3.2f, 2.4f);
                }
            }
            break;
        case GlGatherer:  // walking home with a full basket
            a.person({41, 16}, 10, {39, 29}, {37, 56}, {{39, 33}, {24, 44}, {22, 59}}, {{39, 33}, {56, 46}, {71, 44}}, {{37, 56}, {30, 73}, {18, 89}},
                     {{37, 56}, {50, 72}, {52, 91}}, 5);
            a.line({{62, 56}, {71, 43}, {81, 56}}, 2.4f, 2.4f);
            a.fill({{58, 57}, {86, 57}, {80, 76}, {64, 76}}, 2.5f);
            a.dot(65, 54, 4.5f);
            a.dot(74, 52, 4.5f);
            a.slit({{58, 65}, {85, 65}}, 1.4f);
            break;
        case GlHunter:  // spear drawn back, running
            a.person({51, 25}, 9, {46, 36}, {39, 57}, {{46, 38}, {30, 38}, {33, 22}}, {{46, 39}, {63, 49}, {79, 42}}, {{39, 57}, {60, 66}, {62, 90}},
                     {{39, 57}, {27, 74}, {8, 79}}, 4.8f);
            a.spear({7, 27}, {79, 13}, 2.6f);
            break;
        case GlChild:  // big head, arms up
            a.person({50, 31}, 17, {50, 49}, {50, 65}, {{50, 53}, {31, 52}, {23, 34}}, {{50, 53}, {69, 52}, {77, 34}}, {{50, 65}, {38, 76}, {34, 89}},
                     {{50, 65}, {62, 76}, {68, 89}}, 5);
            break;
        case GlFire:
            a.soft = 3;
            a.line({{50, 64}, {55, 46}, {45, 28}, {52, 8}}, 19, 1);
            a.line({{36, 66}, {25, 52}, {27, 34}}, 12, 1);
            a.line({{64, 66}, {77, 51}, {72, 30}}, 12, 1);
            a.line({{51, 67}, {48, 57}, {53, 45}}, 7, 1, true);
            a.s(14, 77, 86, 93, 5, 5);
            a.s(14, 93, 86, 77, 5, 5);
            break;
        case GlHut:  // hide dome on mammoth bones
            a.fill({{9, 86}, {14, 58}, {29, 37}, {50, 29}, {71, 37}, {86, 58}, {91, 86}}, 3);
            a.line({{50, 33}, {40, 17}, {31, 13}}, 3.8f, 1.6f);
            a.line({{50, 33}, {60, 17}, {69, 13}}, 3.8f, 1.6f);
            a.s(50, 31, 50, 12, 3, 1.5f);
            a.line({{40, 92}, {40, 66}, {50, 57}, {60, 66}, {60, 92}}, 1, 1, true);
            a.fill({{41, 89}, {41, 68}, {50, 60}, {59, 68}, {59, 89}}, 0);
            a.prims.back().cut = true;
            a.slit({{17, 66}, {35, 58}}, 1.6f);
            a.slit({{66, 55}, {83, 66}}, 1.6f);
            break;
        case GlRack:
            a.soft = 1.2f;
            a.line({{17, 18}, {20, 92}}, 4.5f, 4.5f);
            a.line({{83, 18}, {80, 92}}, 4.5f, 4.5f);
            a.s(8, 28, 92, 24, 3.6f, 3.6f);
            for (int i = 0; i < 3; ++i) {
                const float x = 33 + static_cast<float>(i) * 17;
                a.s(x, 26, x, 36, 2, 2);
                a.line({{x, 37}, {x + 3, 50}, {x - 1, 66}}, 6, 3);
            }
            break;
        case GlStockpile:  // log ends stacked
            a.soft = 0;
            for (const vec2 c : {vec2(27, 73), vec2(73, 73), vec2(50, 73), vec2(38.5f, 50), vec2(61.5f, 50), vec2(50, 27)}) {
                a.hole(c.x, c.y, 13);
                a.dot(c.x, c.y, 11.8f);
                a.hole(c.x, c.y, 5.5f);
                a.dot(c.x, c.y, 2.5f);
            }
            a.s(8, 89, 92, 89, 3.5f, 3.5f);
            break;
        case GlLodge:  // long hall under antlers
            a.fill({{7, 89}, {33, 40}, {67, 40}, {93, 89}}, 2.5f);
            a.s(30, 40, 70, 40, 3.5f, 3.5f);
            a.line({{46, 40}, {37, 28}, {21, 25}, {13, 11}}, 3.6f, 1.6f);
            a.line({{54, 40}, {63, 28}, {79, 25}, {87, 11}}, 3.6f, 1.6f);
            a.line({{35, 27}, {35, 12}}, 2.6f, 1.4f);
            a.line({{65, 27}, {65, 12}}, 2.6f, 1.4f);
            a.fill({{41, 92}, {44, 62}, {56, 62}, {59, 92}}, 1);
            a.prims.back().cut = true;
            a.slit({{35, 46}, {21, 82}}, 1.6f);
            a.slit({{65, 46}, {79, 82}}, 1.6f);
            break;
        case GlCampfire:
            a.soft = 1.5f;
            a.line({{50, 60}, {54, 45}, {46, 33}, {52, 18}}, 15, 1);
            a.line({{40, 63}, {32, 52}, {34, 40}}, 8, 1);
            a.line({{61, 63}, {70, 51}, {67, 38}}, 8, 1);
            a.line({{50, 63}, {49, 55}, {53, 48}}, 5.5f, 1, true);
            for (int i = 0; i < 5; ++i) a.dot(17 + static_cast<float>(i) * 16.5f, i == 0 || i == 4 ? 75.0f : i == 2 ? 86.0f : 82.0f, 8);
            break;
        case GlAxe:
            a.line({{19, 90}, {42, 62}, {65, 27}}, 5.5f, 4.5f);
            a.fill({{47, 15}, {68, 11}, {87, 28}, {88, 52}, {73, 45}, {55, 35}}, 3);
            a.slit({{56, 26}, {72, 41}}, 1.8f);
            a.slit({{62, 20}, {77, 34}}, 1.8f);
            break;
        case GlBasket:
            a.line({{22, 48}, {30, 20}, {50, 11}, {70, 20}, {78, 48}}, 4, 4);
            a.fill({{13, 48}, {87, 48}, {75, 86}, {25, 86}}, 4);
            a.s(12, 48, 88, 48, 5, 5);
            a.slit({{17, 59}, {83, 59}}, 1.8f);
            a.slit({{22, 72}, {78, 72}}, 1.8f);
            for (int i = 0; i < 4; ++i) a.slit({{31 + static_cast<float>(i) * 13, 60}, {32 + static_cast<float>(i) * 12, 84}}, 1.6f);
            break;
        case GlHook:
            a.line({{61, 14}, {61, 55}, {59, 74}, {47, 83}, {33, 78}, {27, 62}}, 6.5f, 4);
            a.line({{27, 62}, {28, 49}}, 4, 0.8f);
            a.line({{28, 62}, {40, 67}}, 3, 0.8f);
            a.dot(61, 14, 9);
            a.hole(61, 14, 3.5f);
            a.line({{67, 9}, {80, 4}, {90, 12}}, 1.8f, 1.8f);
            break;
        case GlHides:
            a.fill({{27, 20}, {41, 27}, {59, 27}, {73, 20}, {70, 38}, {76, 50}, {70, 62}, {77, 82}, {59, 75}, {50, 84}, {41, 75}, {23, 82}, {30, 62}, {24, 50}, {30, 38}}, 2);
            for (const vec2 c : {vec2(27, 20), vec2(73, 20), vec2(23, 82), vec2(77, 82)}) a.line({c, c + (c - vec2(50, 50)) * 0.24f}, 3.6f, 2);
            for (int i = 0; i < 6; ++i) {
                const float y = 32 + static_cast<float>(i) * 8.5f;
                a.slit({{45, y}, {55, y + 4}}, 1.6f);
            }
            break;
        case GlAtlatl:
            a.spear({9, 71}, {77, 16}, 2.6f);
            a.line({{15, 89}, {42, 79}, {70, 59}}, 5, 3.6f);
            a.line({{18, 89}, {13, 71}}, 4, 2);
            a.dot(46, 76, 8);
            a.hole(46, 76, 3);
            break;
        case GlFur:  // a pelt with its head and tail still on
            a.fill({{38, 14}, {45, 22}, {55, 22}, {62, 14}, {66, 30}, {84, 32}, {82, 44}, {68, 46}, {69, 64}, {85, 74}, {78, 84}, {60, 76}, {54, 96}, {46, 96}, {40, 76}, {22, 84}, {15, 74}, {31, 64}, {32, 46}, {18, 44}, {16, 32}, {34, 30}}, 2);
            for (int i = 0; i < 4; ++i) {
                const float y = 40 + static_cast<float>(i) * 9;
                a.slit({{42, y}, {44, y + 6}}, 1.6f);
                a.slit({{56, y - 3}, {58, y + 3}}, 1.6f);
            }
            break;
        case GlBone:
            a.s(30, 70, 70, 30, 7, 7);
            a.dot(22, 68, 10);
            a.dot(32, 79, 10);
            a.dot(68, 21, 10);
            a.dot(79, 32, 10);
            a.slit({{40, 64}, {58, 46}}, 1.6f);
            break;
        case GlTusk:
            a.line({{84, 88}, {54, 86}, {28, 66}, {20, 40}, {32, 14}}, 10, 1);
            a.line({{88, 66}, {68, 62}, {52, 46}, {50, 30}, {58, 14}}, 7, 1);
            break;
        case GlFrame:  // a hide laced into a frame
            a.s(16, 8, 16, 94, 4, 4);
            a.s(84, 8, 84, 94, 4, 4);
            a.s(8, 16, 92, 16, 4, 4);
            a.s(8, 84, 92, 84, 4, 4);
            a.fill({{32, 28}, {50, 34}, {68, 28}, {66, 50}, {70, 72}, {50, 67}, {30, 72}, {34, 50}}, 2);
            for (const vec2 c : {vec2(32, 28), vec2(68, 28), vec2(70, 72), vec2(30, 72)}) a.line({c, c + (c - vec2(50, 50)) * 0.55f}, 2, 2);
            break;
        case GlKnapping:  // hammerstone over a core, chips flying
            a.dot(64, 24, 15);
            a.fill({{20, 88}, {26, 60}, {48, 50}, {72, 62}, {78, 88}}, 3);
            a.slit({{48, 52}, {44, 86}}, 2);
            a.fill({{14, 44}, {26, 36}, {24, 48}}, 1);
            a.fill({{30, 26}, {40, 22}, {36, 34}}, 1);
            a.fill({{86, 50}, {94, 42}, {92, 56}}, 1);
            break;
        case GlSmokehouse:
            a.fill({{20, 92}, {34, 44}, {66, 44}, {80, 92}}, 2.5f);
            a.fill({{42, 92}, {44, 68}, {56, 68}, {58, 92}}, 1);
            a.prims.back().cut = true;
            a.line({{50, 42}, {40, 32}, {54, 22}, {46, 8}}, 5, 2);
            a.line({{64, 38}, {60, 28}, {72, 18}}, 3.5f, 1.5f);
            break;
        case GlBoneHouse:  // tusks crossed over a dome of jaws
            a.fill({{6, 90}, {10, 62}, {28, 42}, {50, 35}, {72, 42}, {90, 62}, {94, 90}}, 3);
            a.fill({{38, 92}, {38, 68}, {50, 58}, {62, 68}, {62, 92}}, 1);
            a.prims.back().cut = true;
            a.line({{30, 44}, {28, 22}, {44, 8}}, 5, 1.5f);
            a.line({{70, 44}, {72, 22}, {56, 8}}, 5, 1.5f);
            for (float x : {18.0f, 28.0f, 72.0f, 82.0f}) a.slit({{x, 88}, {50 + (x - 50) * 0.75f, 56}}, 1.8f);
            break;
        case GlSpiritPole:
            a.s(50, 34, 50, 95, 6, 7);
            a.dot(50, 26, 15);
            a.hole(44, 24, 3.5f);
            a.hole(56, 24, 3.5f);
            a.line({{38, 18}, {22, 14}, {16, 2}}, 4, 1.5f);
            a.line({{62, 18}, {78, 14}, {84, 2}}, 4, 1.5f);
            a.line({{44, 50}, {28, 60}, {26, 76}}, 3, 1.5f);
            a.line({{56, 50}, {72, 60}, {74, 76}}, 3, 1.5f);
            break;
        case GlCoat:
            a.fill({{36, 14}, {50, 22}, {64, 14}, {80, 24}, {94, 62}, {80, 68}, {70, 46}, {74, 92}, {26, 92}, {30, 46}, {20, 68}, {6, 62}, {20, 24}}, 3);
            a.slit({{50, 24}, {50, 90}}, 2);
            for (float x : {32.0f, 42.0f, 58.0f, 68.0f}) a.slit({{x, 82}, {x, 92}}, 1.6f);
            break;
        case GlBoot:
            a.fill({{30, 12}, {58, 12}, {58, 56}, {84, 70}, {88, 88}, {28, 88}}, 4);
            a.slit({{28, 26}, {60, 26}}, 2);
            a.slit({{34, 42}, {56, 36}}, 1.8f);
            a.slit({{34, 54}, {56, 48}}, 1.8f);
            break;
        case GlShield:
            a.fill({{50, 6}, {76, 18}, {84, 50}, {74, 80}, {50, 95}, {26, 80}, {16, 50}, {24, 18}}, 3);
            a.hole(50, 50, 13);
            a.dot(50, 50, 7);
            a.slit({{50, 12}, {50, 30}}, 2);
            a.slit({{50, 70}, {50, 90}}, 2);
            break;
        case GlPick:  // an antler with its tine
            a.line({{26, 92}, {40, 60}, {48, 34}, {44, 10}}, 6.5f, 2);
            a.line({{46, 42}, {68, 34}, {86, 44}}, 5.5f, 1.2f);
            a.line({{40, 60}, {24, 50}, {18, 36}}, 4, 1.2f);
            break;
        case GlHarpoon:
            a.line({{16, 92}, {82, 14}}, 3.6f, 3);
            a.fill({{90, 5}, {84, 24}, {72, 14}}, 1);
            for (int i = 0; i < 3; ++i) {
                const vec2 c = vec2(72, 26) + vec2(-10, 12) * static_cast<float>(i);
                a.line({c, c + vec2(-3, -13)}, 3, 0.8f);
                a.line({c, c + vec2(13, 3)}, 3, 0.8f);
            }
            break;
        case GlFlute:
            a.s(16, 80, 78, 22, 7.5f, 6.5f);
            for (int i = 0; i < 4; ++i) a.hole(32 + static_cast<float>(i) * 11, 65 - static_cast<float>(i) * 10.3f, 3.2f);
            a.line({{72, 58}, {84, 50}, {90, 60}}, 2.4f, 2.4f);
            a.line({{58, 80}, {70, 72}, {78, 82}}, 2.4f, 2.4f);
            break;
        case GlFigure:  // a small carved mother
            a.dot(50, 17, 10);
            a.dot(40, 40, 12);
            a.dot(60, 40, 12);
            a.dot(50, 60, 20);
            a.line({{42, 74}, {46, 95}}, 9, 4);
            a.line({{58, 74}, {54, 95}}, 9, 4);
            a.hole(50, 62, 2.5f);
            break;
        case GlToolAge:  // a finished hand axe, shining
            a.soft = 1;
            a.fill({{50, 12}, {66, 34}, {74, 60}, {66, 80}, {50, 88}, {34, 80}, {26, 60}, {34, 34}}, 3);
            a.slit({{50, 20}, {45, 40}, {53, 58}, {47, 80}}, 1.8f);
            a.slit({{45, 40}, {32, 50}}, 1.6f);
            a.slit({{53, 58}, {69, 64}}, 1.6f);
            a.s(8, 31, 19, 37, 3, 2);
            a.s(92, 31, 81, 37, 3, 2);
            a.s(14, 9, 25, 20, 3, 2);
            a.s(86, 9, 75, 20, 3, 2);
            a.s(5, 58, 17, 59, 3, 2);
            a.s(95, 58, 83, 59, 3, 2);
            break;
        case GlAttack:  // crossed spears
            a.spear({12, 88}, {78, 22}, 3.8f);
            a.spear({88, 88}, {22, 22}, 3.8f);
            break;
        case GlStop:  // a barred stone
            a.fill({{32, 11}, {68, 11}, {89, 32}, {89, 68}, {68, 89}, {32, 89}, {11, 68}, {11, 32}}, 3);
            a.slit({{29, 50}, {71, 50}}, 8);
            break;
        case GlRest:  // lying down under a sleep sign
            a.dot(20, 62, 11);
            a.line({{30, 70}, {57, 76}}, 8, 6.5f);
            a.line({{57, 76}, {72, 62}, {89, 79}}, 5, 3.5f);
            a.line({{34, 71}, {48, 62}, {60, 69}}, 3.6f, 2.5f);
            a.s(8, 87, 92, 87, 3, 3);
            a.line({{44, 18}, {62, 18}, {45, 37}, {63, 37}}, 3.2f, 3.2f);
            a.line({{69, 33}, {80, 33}, {70, 45}, {81, 45}}, 2.6f, 2.6f);
            break;
        case GlCancel:
            a.line({{19, 18}, {47, 48}, {83, 83}}, 8, 5.5f);
            a.line({{82, 17}, {53, 49}, {17, 84}}, 8, 5.5f);
            break;
        case GlGrief:  // a cairn and a falling tear
            a.soft = 0.4f;
            a.s(20, 82, 56, 83, 11, 11);
            a.s(26, 62, 48, 60, 9.5f, 9.5f);
            a.s(33, 43, 43, 43, 8.5f, 8.5f);
            a.dot(38, 27, 7);
            a.s(77, 26, 77, 52, 1, 10);
            break;
        case GlSick:  // a fevered face
            a.dot(45, 55, 33);
            a.slit({{27, 41}, {38, 51}}, 3);
            a.slit({{38, 41}, {27, 51}}, 3);
            a.slit({{52, 41}, {63, 51}}, 3);
            a.slit({{63, 41}, {52, 51}}, 3);
            a.slit({{29, 72}, {37, 66}, {45, 73}, {53, 66}, {61, 72}}, 2.8f);
            a.s(83, 12, 83, 27, 0.8f, 6.5f);
            a.s(89, 45, 89, 54, 0.8f, 4.5f);
            break;
        case GlCold:  // hugging oneself, shivering
            a.person({50, 19}, 11, {50, 33}, {50, 60}, {{50, 37}, {33, 50}, {60, 47}}, {{50, 37}, {67, 52}, {40, 54}}, {{50, 60}, {40, 74}, {46, 91}},
                     {{50, 60}, {60, 74}, {55, 91}}, 5.4f);
            a.line({{19, 25}, {12, 37}, {20, 47}, {12, 59}, {19, 70}}, 3, 2);
            a.line({{81, 25}, {88, 37}, {80, 47}, {88, 59}, {81, 70}}, 3, 2);
            break;
        case GlHeart:
            a.dot(32, 38, 21);
            a.dot(68, 38, 21);
            a.fill({{13, 46}, {50, 34}, {87, 46}, {50, 87}}, 2);
            break;
        case GlSkull:
            a.soft = 4;
            a.dot(50, 40, 31);
            a.fill({{33, 56}, {67, 56}, {62, 85}, {38, 85}}, 4);
            a.hole(37, 45, 10);
            a.hole(63, 45, 10);
            a.fill({{50, 54}, {45, 65}, {55, 65}}, 1);
            a.prims.back().cut = true;
            for (float x : {42.0f, 50.0f, 58.0f}) a.slit({{x, 74}, {x, 92}}, 1.8f);
            break;
        case GlHand: a.hand(52, 61, 1.06f); a.soft = 1.2f; break;
        case GlHandPrint2: a.hand(50, 58, 0.86f); a.soft = 1.2f; break;
        case GlDeer:  // leaping, antlers laid back
            a.s(31, 55, 60, 53, 12, 13);
            a.line({{62, 49}, {72, 36}, {76, 28}}, 8, 4.5f);
            a.line({{75, 27}, {87, 33}, {91, 36}}, 5.5f, 2.2f);
            a.line({{73, 25}, {65, 15}, {52, 10}, {39, 13}}, 2.4f, 0.9f);
            a.line({{65, 15}, {66, 5}}, 1.8f, 0.7f);
            a.line({{52, 10}, {50, 2}}, 1.6f, 0.7f);
            a.line({{75, 24}, {79, 11}, {72, 3}}, 2.2f, 0.8f);
            a.line({{79, 11}, {87, 6}}, 1.6f, 0.7f);
            a.line({{75, 26}, {69, 26}}, 2.2f, 0.8f);
            a.line({{62, 58}, {76, 66}, {91, 63}, {96, 68}}, 4.6f, 1.1f);
            a.line({{58, 61}, {66, 73}, {79, 79}, {83, 87}}, 4, 1.1f);
            a.line({{32, 60}, {23, 72}, {10, 73}, {4, 82}}, 6, 1.1f);
            a.line({{37, 62}, {34, 77}, {22, 86}, {19, 94}}, 5, 1.1f);
            a.line({{20, 50}, {12, 42}}, 3.6f, 1.2f);
            break;
        case GlMammoth:  // domed head, humped back, sweeping tusks
            a.soft = 2;
            a.dot(67, 27, 13);                                                       // dome of the head
            a.s(68, 34, 70, 46, 12, 9);
            a.s(43, 36, 56, 41, 18, 13);                                             // shoulder hump
            a.s(23, 49, 43, 43, 13, 18);                                             // hindquarters sloping down
            a.line({{74, 35}, {80, 49}, {78, 66}, {71, 77}, {73, 87}, {79, 87}}, 6.5f, 1.6f);  // trunk curling under
            a.line({{73, 52}, {80, 66}, {90, 70}, {97, 61}, {94, 50}}, 3.2f, 0.7f);  // near tusk
            a.line({{68, 58}, {73, 70}, {84, 79}, {95, 77}}, 2.3f, 0.6f);            // far tusk
            a.line({{19, 55}, {15, 74}, {17, 91}}, 6.5f, 4);
            a.line({{32, 56}, {35, 73}, {31, 90}}, 5.5f, 3.6f);
            a.line({{49, 53}, {47, 73}, {48, 91}}, 7, 4.2f);
            a.line({{60, 52}, {62, 71}, {65, 88}}, 5, 3.4f);
            a.line({{11, 45}, {5, 58}, {6, 68}}, 2.2f, 0.8f);                        // tail
            for (int i = 0; i < 8; ++i) {                                            // shaggy belly
                const float x = 22 + static_cast<float>(i) * 6;
                a.s(x + 2, 54, x - 1, 65 + static_cast<float>((i * 5) % 4), 1.8f, 0.4f);
            }
            a.hole(72, 27, 2.6f);
            a.slit({{58, 20}, {54, 33}, {59, 46}}, 1.5f);                            // ear
            a.slit({{66, 52}, {72, 46}, {74, 38}}, 1.1f);
            break;
        case GlBison:  // the Lascaux giant: hump, lowered head, small quarters
            a.soft = 2;
            a.s(55, 35, 46, 37, 20, 15);           // hump
            a.s(24, 47, 49, 45, 9, 15);            // narrow quarters
            a.s(64, 43, 75, 61, 14, 9);            // neck
            a.s(76, 58, 87, 71, 10, 5.5f);         // head
            a.line({{75, 50}, {86, 46}, {92, 36}, {88, 27}}, 3, 0.7f);
            a.line({{72, 49}, {79, 39}, {78, 29}}, 2.4f, 0.7f);
            for (int i = 0; i < 4; ++i) a.s(70 + static_cast<float>(i) * 4.5f, 67 + static_cast<float>(i) * 2.5f, 65 + static_cast<float>(i) * 4.8f, 80 + static_cast<float>(i) * 2.4f, 2.2f, 0.5f);
            a.line({{62, 54}, {66, 72}, {61, 92}}, 5, 1.6f);
            a.line({{52, 54}, {47, 70}, {37, 82}}, 4.2f, 1.4f);
            a.line({{27, 54}, {31, 72}, {24, 92}}, 4.6f, 1.6f);
            a.line({{20, 50}, {12, 67}, {3, 77}}, 3.8f, 1.2f);
            a.line({{16, 43}, {7, 35}, {6, 23}, {13, 15}}, 2.2f, 0.8f);
            a.s(13, 15, 19, 19, 3.2f, 0.8f);
            for (int i = 0; i < 6; ++i) {          // mane along the hump
                const float x = 41 + static_cast<float>(i) * 6, y = std::abs(static_cast<float>(i) - 2);
                a.s(x, 21 + y * 2.6f, x - 4, 9 + y * 3.4f, 2.4f, 0.4f);
            }
            a.hole(80, 58, 2.4f);
            a.slit({{66, 34}, {63, 46}, {68, 58}}, 1.2f);
            break;
        case GlWolf:
            a.s(33, 51, 56, 50, 9.5f, 13);
            a.line({{58, 47}, {70, 38}}, 10, 7.5f);
            a.line({{70, 37}, {82, 41}, {94, 47}}, 8, 2.2f);
            a.line({{82, 48}, {91, 53}}, 2.6f, 1);
            a.line({{68, 33}, {65, 19}}, 4.2f, 0.7f);
            a.line({{75, 33}, {78, 21}}, 3.6f, 0.7f);
            a.line({{27, 49}, {14, 43}, {9, 30}, {5, 24}}, 8, 1);
            a.line({{58, 58}, {63, 72}, {73, 87}, {79, 87}}, 4.6f, 1.6f);
            a.line({{51, 60}, {49, 74}, {53, 88}}, 3.8f, 1.4f);
            a.line({{34, 56}, {23, 68}, {28, 77}, {21, 89}}, 6, 1.4f);
            a.line({{40, 57}, {37, 71}, {42, 79}, {40, 88}}, 4.4f, 1.3f);
            for (int i = 0; i < 4; ++i) a.s(56 + static_cast<float>(i) * 4, 40 - static_cast<float>(i) * 2.5f, 49 + static_cast<float>(i) * 4, 34 - static_cast<float>(i) * 2.5f, 2.6f, 0.5f);
            a.hole(77, 39, 1.8f);
            break;
        case GlBear:
            a.soft = 3.5f;
            a.s(30, 53, 54, 47, 20, 20);
            a.dot(52, 40, 17);
            a.s(65, 48, 76, 52, 13, 11);
            a.s(79, 54, 92, 61, 8.5f, 4.5f);
            a.dot(72, 38, 4.8f);
            a.dot(83, 41, 4.2f);
            a.line({{58, 58}, {63, 74}, {66, 86}, {74, 88}}, 8, 4);
            a.line({{47, 60}, {45, 75}, {48, 88}}, 7, 4.5f);
            a.line({{22, 62}, {18, 76}, {23, 88}, {30, 89}}, 9, 4);
            a.line({{36, 64}, {36, 78}, {38, 87}}, 7, 4.5f);
            a.dot(9, 49, 4.5f);
            a.hole(79, 49, 2.2f);
            a.slit({{46, 27}, {38, 42}, {40, 62}}, 1.3f);
            break;
        case GlFish:
            a.soft = 1.5f;
            a.line({{86, 50}, {66, 46}, {45, 48}, {25, 51}}, 6, 3.5f);
            a.fill({{93, 50}, {73, 35}, {53, 31}, {35, 40}, {20, 51}, {36, 61}, {55, 68}, {75, 63}}, 2);
            a.fill({{23, 51}, {5, 30}, {12, 51}, {5, 72}}, 1.5f);
            a.fill({{47, 33}, {42, 19}, {62, 31}}, 1);
            a.fill({{54, 66}, {47, 80}, {66, 65}}, 1);
            a.hole(79, 46, 4);
            a.dot(79, 46, 1.6f);
            a.slit({{70, 37}, {65, 49}, {70, 61}}, 1.5f);
            for (int i = 0; i < 3; ++i) a.slit({{56 - static_cast<float>(i) * 9, 41}, {51 - static_cast<float>(i) * 9, 50}, {56 - static_cast<float>(i) * 9, 59}}, 1.2f);
            break;
        case GlSpiral: {
            a.soft = 0.5f;
            vec2 last(50, 50);
            for (int i = 1; i <= 90; ++i) {
                const float t = static_cast<float>(i) * 0.21f, r = static_cast<float>(i) * 0.45f;
                const vec2 p = vec2(50, 50) + r * vec2(std::cos(t), std::sin(t));
                a.s(last.x, last.y, p.x, p.y, 1.6f + static_cast<float>(i) * 0.025f, 1.6f + static_cast<float>(i + 1) * 0.025f);
                last = p;
            }
            break;
        }
        case GlHunt:  // a bowman and a spearman at full stretch
            a.soft = 1;
            a.person({30, 24}, 5.4f, {28, 32}, {21, 50}, {{28, 34}, {37, 37}, {47, 36}}, {{28, 34}, {19, 33}, {29, 36}}, {{21, 50}, {33, 62}, {35, 81}},
                     {{21, 50}, {13, 66}, {2, 72}}, 2.7f);
            a.line({{40, 16}, {48, 25}, {50, 36}, {47, 48}, {39, 57}}, 1.7f, 1.7f);  // bow
            a.line({{40, 16}, {29, 36}, {39, 57}}, 0.7f, 0.7f);                      // string
            a.spear({25, 36}, {55, 35}, 1.1f);
            a.person({75, 42}, 5.4f, {72, 50}, {65, 67}, {{72, 52}, {61, 49}, {64, 38}}, {{72, 52}, {82, 61}, {92, 56}}, {{65, 67}, {79, 74}, {80, 94}},
                     {{65, 67}, {56, 81}, {43, 84}}, 2.7f);
            a.spear({47, 42}, {93, 28}, 1.4f);
            break;
        case GlDance:  // three with joined, raised hands
            a.soft = 1;
            for (int i = 0; i < 3; ++i) {
                const float x = 20 + static_cast<float>(i) * 30, y = i == 1 ? -7.0f : 0.0f, k = i == 1 ? 1.0f : -1.0f;
                a.person({x + 2 * k, 30 + y}, 6.2f, {x, 39 + y}, {x - k, 58 + y}, {{x, 42 + y}, {x - 9, 44 + y}, {x - 15, 32 + y * 0.3f}},
                         {{x, 42 + y}, {x + 9, 44 + y}, {x + 15, 32 + y * 0.3f}}, {{x - k, 58 + y}, {x - 8, 72 + y}, {x - 8 - 3 * k, 88 + y}},
                         {{x - k, 58 + y}, {x + 8, 70 + y}, {x + 7 + 3 * k, 86 + y}}, 2.9f);
                a.s(x + 2 * k, 24 + y, x - 3 * k, 14 + y, 1.6f, 0.6f);  // feather
            }
            break;
        case GlRoot:  // a cattail with its thick root
            a.soft = 0.6f;
            a.line({{56, 62}, {55, 36}, {52, 8}}, 2.4f, 1.8f);
            a.s(54.5f, 34, 53, 17, 6, 6);
            a.line({{57, 60}, {70, 38}, {83, 27}}, 3.2f, 1);
            a.line({{55, 60}, {40, 40}, {30, 30}}, 3.2f, 1);
            a.s(57, 66, 20, 78, 9, 5.5f);
            a.s(57, 66, 84, 80, 9, 4);
            a.line({{34, 76}, {31, 90}}, 1.8f, 0.8f);
            a.line({{70, 76}, {71, 91}}, 1.8f, 0.8f);
            a.slit({{44, 64}, {47, 74}}, 1.8f);
            a.slit({{32, 68}, {34, 79}}, 1.8f);
            break;
        case GlNut:  // hazelnuts in their ragged husks
            a.dot(34, 60, 18);
            a.dot(68, 64, 17);
            a.fill({{34, 88}, {24, 74}, {44, 74}}, 2);
            a.fill({{68, 91}, {59, 77}, {77, 77}}, 2);
            a.fill({{12, 50}, {16, 34}, {24, 40}, {32, 28}, {40, 40}, {51, 34}, {56, 51}, {34, 45}}, 1.5f);
            a.fill({{50, 56}, {53, 41}, {61, 46}, {69, 33}, {76, 46}, {86, 41}, {88, 57}, {69, 50}}, 1.5f);
            a.line({{33, 31}, {46, 13}, {69, 36}}, 2.6f, 2.6f);
            a.slit({{17, 53}, {34, 48}, {53, 54}}, 1.8f);
            a.slit({{53, 59}, {69, 53}, {86, 60}}, 1.8f);
            break;
        case GlDried:  // strips on a line
            a.line({{6, 20}, {50, 25}, {94, 19}}, 2.4f, 2.4f);
            a.fill({{14, 22}, {29, 23}, {31, 50}, {26, 78}, {18, 70}, {13, 46}}, 2);
            a.fill({{42, 25}, {58, 25}, {57, 54}, {60, 84}, {49, 90}, {43, 58}}, 2);
            a.fill({{71, 23}, {86, 21}, {88, 46}, {82, 74}, {75, 68}, {74, 44}}, 2);
            a.slit({{21, 32}, {22, 62}}, 1.5f);
            a.slit({{50, 35}, {51, 76}}, 1.5f);
            a.slit({{79, 31}, {80, 60}}, 1.5f);
            break;
        case GlFat:  // a drop of grease over a cracked bone
            a.fill({{50, 6}, {62, 26}, {66, 40}, {59, 52}, {50, 55}, {41, 52}, {34, 40}, {38, 26}}, 2);
            a.hole(57, 40, 3.5f);
            a.s(22, 76, 43, 76, 6, 5);
            a.s(58, 76, 79, 76, 5, 6);
            a.dot(16, 69, 8);
            a.dot(16, 83, 8);
            a.dot(85, 69, 8);
            a.dot(85, 83, 8);
            break;
        case GlBeads:  // a strand with a pierced tooth in the middle
            a.soft = 0.6f;
            for (int i = 0; i <= 12; ++i) {
                const float t = 3.14159f * static_cast<float>(i) / 12, x = 50 - std::cos(t) * 40, y = 20 + std::sin(t) * 46;
                if (i == 6) continue;
                a.dot(x, y, i % 2 ? 5.2f : 7.0f);
            }
            a.line({{10, 20}, {22, 9}, {50, 6}, {78, 9}, {90, 20}}, 1.6f, 1.6f);
            a.fill({{42, 62}, {58, 62}, {59, 78}, {50, 96}, {41, 78}}, 2);
            a.hole(50, 68, 3);
            break;
        case GlSnare:  // a bent sapling, a loop, a hare
            a.soft = 0.6f;
            a.line({{12, 92}, {13, 55}, {24, 22}, {46, 9}, {62, 16}}, 3.6f, 1.6f);
            a.line({{62, 16}, {64, 34}}, 1.3f, 1.3f);
            a.line({{64, 34}, {51, 45}, {51, 61}, {64, 71}, {78, 61}, {78, 45}, {64, 34}}, 1.8f, 1.8f);
            a.s(46, 80, 62, 78, 10, 9);
            a.dot(74, 72, 7.5f);
            a.s(73, 67, 66, 50, 3, 2);
            a.s(77, 67, 74, 49, 3, 2);
            a.s(40, 88, 54, 91, 4, 3);
            a.dot(35, 77, 4);
            break;
        case GlDig:  // a stick levers up a clod
            a.line({{88, 6}, {60, 48}, {44, 70}}, 5, 3.4f);
            a.fill({{47, 60}, {36, 84}, {30, 78}}, 1.5f);
            a.line({{4, 78}, {24, 79}, {34, 90}, {52, 88}, {62, 76}, {96, 77}}, 3.4f, 3.4f);
            a.dot(20, 62, 8);
            a.dot(10, 69, 5);
            a.dot(33, 66, 4.5f);
            a.dot(26, 47, 3.5f);
            break;
        case GlStoragePit:  // a joint down in the ground, a lid of poles over it
            a.line({{4, 34}, {24, 33}}, 3.4f, 3.4f);
            a.line({{76, 33}, {96, 34}}, 3.4f, 3.4f);
            a.line({{24, 33}, {25, 70}, {36, 90}, {64, 90}, {75, 70}, {76, 33}}, 3.6f, 3.6f);
            a.line({{16, 20}, {84, 18}}, 3.6f, 3);
            a.line({{30, 26}, {38, 12}}, 2.4f, 1.6f);
            a.line({{58, 26}, {66, 10}}, 2.4f, 1.6f);
            a.fill({{40, 52}, {56, 46}, {64, 56}, {58, 70}, {44, 68}}, 3);
            a.line({{44, 66}, {36, 78}}, 3, 3);
            a.dot(35, 80, 4);
            break;
        case GlTrapPit:  // a stag going down
            a.line({{4, 40}, {24, 40}, {30, 92}, {70, 92}, {76, 40}, {96, 40}}, 3.4f, 3.4f);
            a.fill({{42, 38}, {62, 24}, {68, 32}, {52, 52}, {44, 50}}, 2);
            a.line({{46, 46}, {40, 60}}, 4, 3.4f);
            a.s(39, 62, 34, 70, 5, 2.6f);
            a.line({{36, 56}, {24, 52}, {16, 56}}, 1.8f, 1);
            a.line({{36, 54}, {26, 42}, {24, 30}}, 1.8f, 1);
            a.line({{64, 28}, {76, 14}}, 2.6f, 1.6f);
            a.line({{60, 26}, {62, 10}}, 2.6f, 1.6f);
            a.line({{52, 52}, {56, 66}}, 2.6f, 1.6f);
            break;
        case GlRoastPit:  // a joint on hot stones, steam over it
            a.line({{4, 46}, {20, 46}, {25, 78}, {40, 92}, {60, 92}, {75, 78}, {80, 46}, {96, 46}}, 3.6f, 3.6f);
            for (const vec2 at : {vec2(36, 79), vec2(50, 84), vec2(64, 79)}) a.dot(at.x, at.y, 7);
            a.fill({{36, 60}, {50, 50}, {64, 56}, {62, 67}, {44, 70}}, 3);
            a.line({{62, 56}, {74, 48}}, 3, 3);
            a.dot(75, 46, 4);
            for (int i = 0; i < 3; ++i) a.s(32 + 18 * static_cast<float>(i), 38, 36 + 18 * static_cast<float>(i), 8 + 5 * static_cast<float>(i % 2), 9, 2.2f);
            break;
        case GlEarthHouse:  // a low roof, the floor below the grass
            a.line({{2, 56}, {16, 56}}, 3.4f, 3.4f);
            a.line({{84, 56}, {98, 56}}, 3.4f, 3.4f);
            a.fill({{12, 54}, {28, 30}, {50, 20}, {72, 30}, {88, 54}, {74, 54}, {62, 42}, {50, 37}, {38, 42}, {26, 54}}, 2);
            a.line({{20, 56}, {22, 86}, {78, 86}, {80, 56}}, 3.4f, 3.4f);
            a.line({{50, 82}, {44, 72}, {50, 58}, {56, 72}, {50, 82}}, 3.6f, 3);
            a.line({{56, 18}, {60, 9}, {54, 2}}, 2, 1);
            break;
        case GlFence:  // stakes and brush
            a.soft = 0.8f;
            for (int i = 0; i < 5; ++i) {
                const float x = 12 + 19 * static_cast<float>(i);
                a.line({{x - 2, 90}, {x + 1, 28 + 6 * static_cast<float>(i % 2)}}, 3.4f, 2);
            }
            a.line({{4, 50}, {26, 44}, {48, 52}, {72, 45}, {96, 50}}, 2.4f, 2);
            a.line({{4, 66}, {28, 72}, {50, 64}, {74, 71}, {96, 65}}, 2.4f, 2);
            for (int i = 0; i < 4; ++i) {
                const float x = 20 + 20 * static_cast<float>(i);
                a.line({{x, 58}, {x + 9, 36}}, 1.6f, 0.8f);
                a.line({{x, 60}, {x - 9, 40}}, 1.6f, 0.8f);
            }
            break;
        case GlPalisade:  // pointed trunks
            a.soft = 0;
            for (int i = 0; i < 5; ++i) {
                const float x = 10 + 20 * static_cast<float>(i), top = 14 + 5 * static_cast<float>(i % 2);
                a.fill({{x - 6, 92}, {x - 6, top + 14}, {x, top - 6}, {x + 6, top + 14}, {x + 6, 92}}, 1.4f);
            }
            a.slit({{0, 44}, {100, 46}}, 2.2f);
            a.line({{2, 45}, {98, 47}}, 1.3f, 1.3f);
            break;
        case GlGate:  // the way in between
            a.soft = 0;
            for (float x : {9.0f, 25.0f, 75.0f, 91.0f}) a.fill({{x - 5.5f, 92}, {x - 5.5f, 26}, {x, 8}, {x + 5.5f, 26}, {x + 5.5f, 92}}, 1.4f);
            a.line({{16, 34}, {84, 32}}, 4, 4);
            a.line({{42, 92}, {58, 62}}, 1, 1);
            a.dot(50, 50, 6);
            a.line({{50, 56}, {50, 74}}, 4, 3.4f);
            a.line({{50, 74}, {42, 92}}, 3, 2);
            a.line({{50, 74}, {58, 92}}, 3, 2);
            a.line({{50, 60}, {40, 70}}, 2.4f, 1.6f);
            a.line({{50, 60}, {61, 68}}, 2.4f, 1.6f);
            break;
        case GlDitch:  // cut on one side, thrown up on the other
            a.line({{2, 52}, {16, 52}, {28, 86}, {46, 86}, {58, 50}}, 3.8f, 3.8f);
            a.fill({{54, 54}, {64, 32}, {76, 22}, {86, 32}, {96, 54}}, 2.5f);
            a.line({{36, 74}, {42, 48}, {58, 26}}, 2.2f, 2.2f);
            a.fill({{66, 16}, {52, 20}, {60, 32}}, 0.8f);
            break;
        case GlLevel:  // a slope, and the floor cut into it
            a.line({{4, 88}, {28, 76}, {32, 58}, {72, 57}, {76, 40}, {96, 22}}, 4.2f, 4.2f);
            for (int i = 0; i < 3; ++i) a.dot(40 + 12 * static_cast<float>(i), 80 + 4 * static_cast<float>(i % 2), 2.8f);
            a.line({{36, 44}, {66, 43}}, 2, 2);
            a.fill({{30, 44}, {40, 38}, {40, 50}}, 0.6f);
            a.fill({{72, 43}, {62, 37}, {62, 49}}, 0.6f);
            break;
        case GlLamp:  // a hollow stone, a row of small flames along its rim
            a.fill({{6, 62}, {94, 60}, {82, 82}, {60, 92}, {36, 91}, {16, 82}}, 3);
            a.slit({{20, 71}, {50, 75}, {80, 70}}, 1.8f);
            for (int i = 0; i < 3; ++i) {
                const float x = 26 + 24 * static_cast<float>(i), tall = i == 1 ? 44.0f : 30.0f;
                a.fill({{x - 8, 48}, {x - 5, 56 - tall * 0.5f}, {x + 2, 54 - tall}, {x + 8, 56 - tall * 0.4f}, {x + 7, 50}, {x, 55}}, 1.5f);
            }
            break;
        case GlSeal:  // lying on its side of the shore, head up
            a.line({{16, 72}, {34, 66}, {54, 62}, {70, 50}, {78, 34}}, 7, 11);
            a.s(40, 68, 58, 66, 15, 15);
            a.dot(82, 29, 10);
            a.line({{86, 30}, {95, 34}}, 5.5f, 4);
            a.hole(85, 26, 2);
            a.fill({{18, 72}, {2, 58}, {8, 72}, {1, 84}}, 1.5f);
            a.fill({{60, 72}, {74, 90}, {62, 88}}, 2);
            a.line({{0, 94}, {30, 92}, {62, 95}, {98, 92}}, 2.2f, 2.2f);
            break;
        case GlNorth:  // people on their way, one star over them
            a.fill({{50, 2}, {54, 17}, {69, 21}, {54, 25}, {50, 40}, {46, 25}, {31, 21}, {46, 17}}, 0.6f);
            for (int i = 0; i < 3; ++i) {
                const float x = 20 + 29 * static_cast<float>(i), y = 58 - 4 * static_cast<float>(i);
                a.dot(x + 3, y, 5.5f);
                a.line({{x + 2, y + 6}, {x, y + 20}}, 5, 4);
                a.line({{x, y + 20}, {x - 7, y + 36}}, 3, 1.8f);
                a.line({{x, y + 20}, {x + 8, y + 34}}, 3, 1.8f);
                a.line({{x + 10, y + 2}, {x + 7, y + 34}}, 1.3f, 1.3f);
            }
            break;
    }
    return a;
}

float roundCone(vec2 p, vec2 a, vec2 b, float r1, float r2) {
    const vec2 ba = b - a, pa = p - a;
    const float l2 = glm::dot(ba, ba), rr = r1 - r2, a2 = l2 - rr * rr;
    if (a2 <= 0.0001f) return r1 > r2 ? glm::length(pa) - r1 : glm::length(p - b) - r2;
    const float il2 = 1 / l2, y = glm::dot(pa, ba), z = y - l2;
    const vec2 q = pa * l2 - ba * y;
    const float x2 = glm::dot(q, q), y2 = y * y * l2, z2 = z * z * l2;
    const float k = (rr < 0 ? -1.0f : 1.0f) * rr * rr * x2;
    if ((z < 0 ? -1.0f : 1.0f) * a2 * z2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if ((y < 0 ? -1.0f : 1.0f) * a2 * y2 < k) return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

float polygon(vec2 p, const std::vector<vec2>& v) {
    float d = glm::dot(p - v[0], p - v[0]), sign = 1;
    for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i, ++i) {
        const vec2 e = v[j] - v[i], w = p - v[i];
        const vec2 b = w - e * glm::clamp(glm::dot(w, e) / glm::dot(e, e), 0.0f, 1.0f);
        d = std::min(d, glm::dot(b, b));
        const bool c0 = p.y >= v[i].y, c1 = p.y < v[j].y, c2 = e.x * w.y > e.y * w.x;
        if ((c0 && c1 && c2) || (!c0 && !c1 && !c2)) sign = -sign;
    }
    return sign * std::sqrt(d);
}

float hash(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(y) * 0xd8163841u;
    h = (h ^ (h >> 13)) * 0x5bd1e995u;
    return static_cast<float>((h ^ (h >> 15)) & 0xFFFF) / 65535.0f;
}
float noise(vec2 p) {
    const vec2 i = glm::floor(p), f = p - i, u = f * f * (3.0f - 2.0f * f);
    const int x = static_cast<int>(i.x), y = static_cast<int>(i.y);
    return glm::mix(glm::mix(hash(x, y), hash(x + 1, y), u.x), glm::mix(hash(x, y + 1), hash(x + 1, y + 1), u.x), u.y);
}

}  // namespace

std::vector<uint8_t> rasteriseGlyphs() {
    constexpr int n = kGlyphColumns * kGlyphCell;
    std::vector<uint8_t> px(static_cast<size_t>(n) * static_cast<size_t>(kGlyphRows * kGlyphCell), 0);
    constexpr float unit = 100.0f / kGlyphCell;  // field units per texel
    for (int g = 0; g < GlCount; ++g) {
        const Art art = paint(g);
        const bool wall = g >= GlHand && g <= GlHandPrint2, stencil = g == GlHandPrint2;
        // Icons are shown small, so their edges stay calmer and softer than the wall figures'.
        const float ragged = wall ? 2.6f : 1.5f, edge = unit * (wall ? 1.5f : 2.0f);
        for (int y = 0; y < kGlyphCell; ++y)
            for (int x = 0; x < kGlyphCell; ++x) {
                const vec2 p((static_cast<float>(x) + 0.5f) * unit, (static_cast<float>(y) + 0.5f) * unit);
                const vec2 seed = p + vec2(static_cast<float>(g) * 137.0f, static_cast<float>(g) * 71.0f);
                float d = 1000;
                for (const Prim& q : art.prims) {
                    const float s = q.patch ? polygon(p, q.pts) - q.r0 : roundCone(p, q.pts[0], q.pts[1], q.r0, q.r1);
                    if (q.cut) d = std::max(d, -s);
                    else {
                        const float h = art.soft > 0 ? std::max(art.soft - std::abs(d - s), 0.0f) / art.soft : 0.0f;
                        d = std::min(d, s) - h * h * art.soft * 0.25f;
                    }
                }
                d += (noise(seed * 0.16f) - 0.5f) * ragged + (noise(seed * 0.55f) - 0.5f) * ragged * 0.7f;
                float a;
                if (stencil) {  // pigment blown round a hand pressed to the rock
                    const float spray = std::exp(-std::max(d, 0.0f) / 11.0f) * glm::clamp((47.0f - glm::distance(p, vec2(50, 52))) / 14.0f, 0.0f, 1.0f);
                    const float fleck = noise(seed * 0.75f) * 0.7f + noise(seed * 0.3f) * 0.5f;
                    a = glm::clamp(d / edge, 0.0f, 1.0f) * glm::clamp(spray * 1.9f - 0.75f + fleck, 0.0f, 1.0f) * glm::clamp(spray * 5.0f, 0.0f, 1.0f);
                } else {
                    a = glm::clamp(0.5f - d / edge, 0.0f, 1.0f);
                    // Pigment lies unevenly: thin patches and pits where the rock shows through.
                    const float thin = noise(seed * 0.09f), pit = noise(seed * 0.42f);
                    a *= 1.0f - (wall ? 0.28f : 0.14f) * glm::smoothstep(0.45f, 0.85f, thin) - (wall ? 0.4f : 0.15f) * glm::smoothstep(0.72f, 0.92f, pit);
                }
                const int ox = g % kGlyphColumns * kGlyphCell, oy = g / kGlyphColumns * kGlyphCell;
                px[static_cast<size_t>(oy + y) * static_cast<size_t>(n) + static_cast<size_t>(ox + x)] = static_cast<uint8_t>(a * 255.0f + 0.5f);
            }
    }
    return px;
}

}  // namespace engine
