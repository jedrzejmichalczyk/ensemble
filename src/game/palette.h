// The colour script: what the light is like at every hour, and what the year does to the land.
// Few colours at a time. Rock, straw and smoke for the day, so that ochre, blood and fire have the warm end to themselves.
#pragma once
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

namespace game::palette {
using glm::vec3, glm::vec4;

struct Mood {
    float hour;             // 0 midnight, 0.5 noon
    vec3 sun, sky;          // the light itself, and what comes from everywhere else
    vec3 low, high;         // what shade and light are tinted with in the finished picture
    float cold, contrast;   // how much of their colour cold things keep; how hard the picture is
    float mist;
};

constexpr Mood kDay[] = {
    {0.00f, {0.250f, 0.355f, 0.545f}, {0.066f, 0.096f, 0.160f}, {0.84f, 0.97f, 1.14f}, {1.00f, 1.01f, 0.98f}, 0.62f, 0.34f, 0.047f},    // the moon: silver, not blue
    {0.19f, {0.270f, 0.360f, 0.540f}, {0.090f, 0.115f, 0.185f}, {0.86f, 0.95f, 1.16f}, {1.02f, 1.00f, 0.99f}, 0.66f, 0.30f, 0.070f},    // the cold hour before anyone stirs
    {0.25f, {1.750f, 0.900f, 0.580f}, {0.255f, 0.250f, 0.360f}, {0.92f, 0.94f, 1.17f}, {1.10f, 0.97f, 0.88f}, 0.80f, 0.32f, 0.150f},    // dawn: rose on the frost, mist in every hollow
    {0.33f, {1.780f, 1.370f, 0.960f}, {0.320f, 0.365f, 0.455f}, {0.90f, 0.98f, 1.11f}, {1.06f, 1.00f, 0.90f}, 0.78f, 0.36f, 0.060f},    // morning, clear and cold
    {0.50f, {1.480f, 1.300f, 1.050f}, {0.350f, 0.395f, 0.475f}, {0.89f, 0.98f, 1.10f}, {1.05f, 1.00f, 0.91f}, 0.76f, 0.34f, 0.014f},    // noon, the plainest light there is
    {0.65f, {1.700f, 1.260f, 0.820f}, {0.340f, 0.370f, 0.450f}, {0.90f, 0.97f, 1.12f}, {1.08f, 1.00f, 0.87f}, 0.74f, 0.37f, 0.018f},    // the afternoon grows long
    {0.735f,{2.450f, 1.240f, 0.560f}, {0.350f, 0.330f, 0.440f}, {0.91f, 0.94f, 1.17f}, {1.13f, 0.99f, 0.80f}, 0.72f, 0.42f, 0.040f},    // gold: the hour of the hunters coming home
    {0.785f,{1.560f, 0.620f, 0.340f}, {0.215f, 0.215f, 0.320f}, {0.92f, 0.93f, 1.15f}, {1.13f, 0.96f, 0.85f}, 0.68f, 0.40f, 0.055f},    // embers and violet
    {0.84f, {0.290f, 0.355f, 0.540f}, {0.084f, 0.104f, 0.185f}, {0.85f, 0.95f, 1.16f}, {1.02f, 1.00f, 0.98f}, 0.66f, 0.33f, 0.050f},    // the fires are all there is
    {1.00f, {0.250f, 0.355f, 0.545f}, {0.066f, 0.096f, 0.160f}, {0.84f, 0.97f, 1.14f}, {1.00f, 1.01f, 0.98f}, 0.62f, 0.34f, 0.047f}};

inline Mood blend(const Mood& a, const Mood& b, float t) {
    return {glm::mix(a.hour, b.hour, t), glm::mix(a.sun, b.sun, t), glm::mix(a.sky, b.sky, t), glm::mix(a.low, b.low, t), glm::mix(a.high, b.high, t),
            glm::mix(a.cold, b.cold, t), glm::mix(a.contrast, b.contrast, t), glm::mix(a.mist, b.mist, t)};
}

inline Mood at(float hour) {
    size_t i = 0;
    while (i + 2 < std::size(kDay) && kDay[i + 1].hour <= hour) ++i;
    return blend(kDay[i], kDay[i + 1], glm::smoothstep(kDay[i].hour, kDay[i + 1].hour, hour));
}

// Where the sun stands, from the latitude, the day of the year (0 to 6, the thaw first) and the hour.
struct Sky {
    float up;               // degrees above the horizon
    float half;             // half the length of the day, as a part of a day and night
    float turn;             // hour angle: 0 at noon, positive in the afternoon
};
inline Sky sky(float latitude, float when, float hour) {
    const float phi = glm::radians(latitude), tilt = glm::radians(-23.4f) * std::cos(glm::two_pi<float>() * (when - 5) / 6);      // the solstice lies between the two winter days
    const float turn = (hour - 0.5f) * glm::two_pi<float>();
    return {glm::degrees(std::asin(std::sin(phi) * std::sin(tilt) + std::cos(phi) * std::cos(tilt) * std::cos(turn))),
            std::acos(glm::clamp(-std::tan(phi) * std::tan(tilt), -1.0f, 1.0f)) / glm::two_pi<float>(), turn};
}

// The light follows the height of the sun, so a winter noon in the north is one long dawn, and in the far north a blue hour.
inline Mood under(const Sky& s) {
    const auto hour = [&](const float (&at)[6][2]) {
        size_t i = 0;
        while (i < 4 && s.up > at[i + 1][0]) ++i;
        return glm::mix(at[i][1], at[i + 1][1], glm::clamp((s.up - at[i][0]) / (at[i + 1][0] - at[i][0]), 0.0f, 1.0f));
    };
    constexpr float morning[6][2] = {{-14, 0.0f}, {-6, 0.19f}, {0, 0.228f}, {5, 0.25f}, {15, 0.33f}, {36, 0.50f}};
    constexpr float evening[6][2] = {{-14, 1.0f}, {-6, 0.84f}, {0, 0.785f}, {7, 0.735f}, {18, 0.65f}, {36, 0.50f}};
    return blend(at(hour(morning)), at(hour(evening)), glm::smoothstep(-0.5f, 0.5f, std::sin(s.turn)));
}

// Snow light: the sun is pale, the shade is full of sky. A storm takes both away.
inline Mood weathered(Mood m, float day, float snow, float gloom) {
    m.sun *= glm::mix(vec3(1), vec3(0.80f, 0.79f, 0.82f), snow);
    m.high = glm::mix(m.high, vec3(1.01f, 1.0f, 0.985f), snow * 0.55f);
    m.low = glm::mix(m.low, vec3(0.88f, 0.98f, 1.15f), snow * 0.6f);
    m.mist += 0.03f * snow + 0.16f * gloom;
    m.sun = glm::mix(m.sun, vec3(0.20f, 0.24f, 0.31f) * day + vec3(0.03f), gloom * 0.92f);
    m.sky = glm::mix(m.sky, vec3(0.36f, 0.42f, 0.52f) * day + vec3(0.05f, 0.06f, 0.09f), gloom * 0.6f);
    m.cold = glm::mix(m.cold, 0.60f, gloom), m.contrast = glm::mix(m.contrast, 0.22f, gloom * 0.7f);
    return m;
}

struct Year { float fresh, fall; };     // how green it is, how far autumn has got. See shaders/meadow.glsl
constexpr Year kYear[] = {{0.55f, 0.0f}, {1.0f, 0.0f}, {0.10f, 1.0f}, {0.0f, 0.55f}};      // spring, summer, autumn, winter

}  // namespace game::palette
