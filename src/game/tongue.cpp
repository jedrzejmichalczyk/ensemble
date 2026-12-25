#include "game/tongue.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace game {
namespace {

using Lines = std::vector<std::vector<Syllable>>;

const Lines& lines(Say s) {
    static const Lines kLines[kSays] = {
        {   // Chosen: every one of them a question
            {{' ', 'm', 0, 5, 0.30f, 0.8f}},
            {{'h', 'a', 1, 6, 0.26f, 1.0f}},
            {{'y', 'o', 3, -1, 0.17f, 0.8f}, {'n', 'a', 1, 6, 0.27f, 1.0f}},
            {{' ', 'e', 0, 1, 0.13f, 0.7f}, {'y', 'a', 3, 5, 0.27f, 1.0f}},
            {{'t', 'a', 2, 0, 0.13f, 0.9f}, {'r', 'u', 0, 0, 0.13f, 0.7f}, {'n', 'o', 1, 5, 0.27f, 0.9f}},
            {{' ', 'm', 2, -1, 0.18f, 0.6f}, {'w', 'a', 1, 6, 0.28f, 1.0f}},
        },
        {   // Yes: down to rest
            {{'h', 'o', 2, -4, 0.25f, 1.0f}},
            {{'h', 'a', 1, 1, 0.13f, 0.8f}, {'y', 'a', 3, -6, 0.27f, 1.0f}},
            {{'n', 'a', 4, 0, 0.13f, 0.9f}, {'k', 'u', 0, -3, 0.23f, 1.0f}},
            {{' ', 'u', 0, 0, 0.12f, 0.6f}, {'m', 'a', 4, -1, 0.17f, 1.0f}, {'t', 'a', 0, -4, 0.23f, 0.9f}},
            {{' ', 'e', 3, 0, 0.15f, 0.9f}, {'h', 'o', 1, -5, 0.27f, 1.0f}},
            {{'m', 'm', 3, -3, 0.17f, 0.7f}, {'h', 'm', 0, -2, 0.25f, 0.8f}},
        },
        {   // Fight
            {{'h', 'a', 3, 3, 0.17f, 0.9f}, {'y', 'a', 8, -5, 0.35f, 1.0f}},
            {{'k', 'a', 7, 0, 0.13f, 1.0f}, {'t', 'a', 8, -7, 0.29f, 1.0f}},
            {{'r', 'r', 1, 4, 0.25f, 0.8f}, {'r', 'a', 7, 1, 0.17f, 1.0f}, {'h', 'o', 6, -7, 0.31f, 1.0f}},
            {{'h', 'o', 5, 0, 0.13f, 1.0f}, {'k', 'a', 7, 0, 0.13f, 0.9f}, {'h', 'o', 5, -5, 0.27f, 1.0f}},
            {{'t', 'u', 4, 0, 0.12f, 0.9f}, {'r', 'a', 7, 1, 0.15f, 1.0f}, {'k', 'a', 9, -8, 0.29f, 1.0f}},
        },
        {   // Enough: that was once too often
            {{' ', 'a', 7, -2, 0.20f, 0.9f}, {'y', 'i', 6, -9, 0.35f, 1.0f}},
            {{'n', 'a', 6, 0, 0.11f, 1.0f}, {'n', 'a', 5, 0, 0.11f, 0.9f}, {'n', 'a', 4, 0, 0.11f, 0.9f}, {'n', 'a', 3, 0, 0.11f, 0.8f}, {'k', 'u', 6, -8, 0.29f, 1.0f}},
            {{'h', 'a', 8, -1, 0.14f, 1.0f}, {'h', 'a', 7, -1, 0.14f, 1.0f}, {'h', 'a', 5, -1, 0.14f, 0.9f}, {'h', 'a', 3, -1, 0.15f, 0.8f}, {'h', 'e', 1, -2, 0.21f, 0.6f}},      // it tickles
            {{'h', 'u', 5, -9, 0.65f, 0.8f}},                                                                                                                                     // a long sigh
            {{'m', 'm', 0, 0, 0.29f, 0.7f}, {'m', 'm', 3, 0, 0.29f, 0.7f}, {'m', 'm', 5, 0, 0.21f, 0.7f}, {'m', 'm', 7, 0, 0.21f, 0.8f}, {'m', 'm', 5, 0, 0.55f, 0.7f}},          // is that all? then one may as well hum
            {{'t', 'a', 3, 0, 0.12f, 0.9f}, {'r', 'u', 1, 0, 0.12f, 0.8f}, {'n', 'o', 3, 1, 0.15f, 0.9f}, {' ', '.', 0, 0, 0.13f, 0.0f}, {'t', 'a', 7, 0, 0.13f, 1.0f}, {'r', 'u', 5, 0, 0.13f, 1.0f}, {'n', 'o', 9, -5, 0.33f, 1.0f}},   // the same words again, slowly and loudly
            {{'b', 'r', 2, -5, 0.60f, 1.0f}},                                                                                                                                     // through the lips, like a horse
        },
        {   // Sore
            {{'h', 'u', 3, -5, 0.45f, 0.8f}},
            {{' ', 'e', 4, -3, 0.17f, 0.7f}, {'h', 'a', 1, -5, 0.39f, 0.8f}},
            {{'n', 'm', 5, -6, 0.42f, 0.8f}},
        },
        {   // Cold
            {{'b', 'r', 3, -2, 0.55f, 0.8f}},
            {{'h', 'u', 5, 0, 0.09f, 0.8f}, {'h', 'u', 5, 0, 0.09f, 0.8f}, {'h', 'u', 4, -3, 0.23f, 0.8f}},
        },
        {   // Sleepy
            {{'h', 'm', 0, 2, 0.35f, 0.5f}, {'m', 'a', 0, -4, 0.40f, 0.4f}},
            {{' ', 'm', -2, 3, 0.55f, 0.5f}},
        },
        {   // Chat
            {{'n', 'a', 2, 0, 0.14f, 0.8f}, {'y', 'e', 3, 0, 0.13f, 0.7f}, {'t', 'o', 1, 0, 0.13f, 0.7f}, {'m', 'a', 4, -1, 0.17f, 0.9f}, {'r', 'u', 0, -3, 0.25f, 0.7f}},
            {{'k', 'i', 5, 0, 0.12f, 0.8f}, {'n', 'a', 3, 0, 0.13f, 0.8f}, {' ', '.', 0, 0, 0.15f, 0.0f}, {'h', 'o', 2, 0, 0.13f, 0.8f}, {'w', 'a', 4, -2, 0.18f, 0.9f}, {'n', 'e', 1, 4, 0.25f, 0.8f}},
            {{' ', 'm', 1, 2, 0.21f, 0.5f}, {' ', '.', 0, 0, 0.11f, 0.0f}, {'t', 'a', 3, 0, 0.13f, 0.8f}, {'g', 'u', 1, 0, 0.13f, 0.7f}, {'d', 'e', 2, -4, 0.25f, 0.7f}},
            {{'h', 'e', 6, -1, 0.13f, 0.7f}, {'h', 'e', 5, -1, 0.13f, 0.7f}, {'h', 'e', 3, -2, 0.21f, 0.6f}},
            {{'w', 'o', 2, 1, 0.17f, 0.8f}, {'r', 'a', 5, -1, 0.15f, 0.9f}, {'k', 'o', 3, 0, 0.13f, 0.8f}, {'n', 'i', 2, 0, 0.13f, 0.7f}, {'d', 'a', 3, 0, 0.13f, 0.8f}, {'m', 'o', 0, -3, 0.27f, 0.7f}},
            {{'y', 'a', 3, -3, 0.23f, 0.8f}, {' ', '.', 0, 0, 0.13f, 0.0f}, {'y', 'a', 2, -3, 0.25f, 0.6f}},
        },
    };
    return kLines[static_cast<int>(s)];
}

Mouth shapeOf(char vowel) {
    switch (vowel) {
        case 'a': return {1.0f, 0.10f};
        case 'e': return {0.60f, 0.45f};
        case 'i': return {0.30f, 0.80f};
        case 'o': return {0.68f, -0.45f};
        case 'u': return {0.32f, -0.80f};
        case 'r': return {0.16f, -0.10f};
        default: return {0, 0};
    }
}

Mouth raw(Phrase p, float t) {
    if (t < 0) return {0, 0};
    for (const Syllable& s : p) {
        if (t < s.length) {
            const Mouth m = shapeOf(s.vowel);
            const bool shut = s.onset == 'm' || s.onset == 'b', part = s.onset != ' ' && s.onset != 'h';
            const float in = std::clamp(t / 0.075f, 0.0f, 1.0f), from = shut ? 0.0f : part ? 0.3f : 0.8f;
            return {m.open * (from + (1 - from) * in) * (1 - 0.35f * t / s.length) * (0.55f + 0.45f * s.weight), m.wide};
        }
        t -= s.length;
    }
    return {0, 0};
}

}  // namespace

int phrasesOf(Say s) { return static_cast<int>(lines(s).size()); }
Phrase phraseOf(Say s, int which) { const Lines& l = lines(s); return l[static_cast<size_t>(which) % l.size()]; }

float lasts(Phrase p) {
    float sum = 0;
    for (const Syllable& s : p) sum += s.length;
    return sum + 0.06f;
}

Mouth mouthAt(Phrase p, float t) {          // flesh is slower than sound, and starts sooner
    Mouth m{0, 0};
    for (int i = -3; i <= 3; ++i) {
        const Mouth at = raw(p, t + 0.02f + 0.014f * static_cast<float>(i));
        m.open += at.open / 7, m.wide += at.wide / 7;
    }
    return m;
}

}  // namespace game
