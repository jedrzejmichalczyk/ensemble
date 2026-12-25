#include "game/sounds.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace game {
namespace {

using engine::Wave;
constexpr float kRate = static_cast<float>(engine::kSampleRate), kTau = 6.2831853f;

struct Noise {
    uint32_t s;
    explicit Noise(uint32_t seed) : s(seed * 2654435761u | 1u) {}
    float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s) / 2147483648.0f - 1; }
    float range(float a, float b) { return a + (b - a) * ((*this)() * 0.5f + 0.5f); }
};

// Resonant band-pass (state variable). Rings at `hz`; q sets how long.
struct Band {
    float low = 0, band = 0, g = 0, at = -1;
    float operator()(float in, float hz, float q) {
        if (std::abs(hz - at) > hz * 0.002f) at = hz, g = std::tan(3.14159265f * std::min(hz, kRate * 0.45f) / kRate);
        const float k = 1 / q;
        const float a = 1 / (1 + g * (g + k)), v = (in - low - (k + g) * band) * a * g;
        const float b = band + v;
        const float l = low + b * g;
        band = b + v;
        low = l + b * g;
        return b * k;
    }
};
struct Low {
    float y = 0;
    float operator()(float in, float hz) { return y += (in - y) * (1 - std::exp(-kTau * hz / kRate)); }
};

Wave make(float seconds, const std::function<float(float)>& f) {
    Wave w(static_cast<size_t>(seconds * kRate));
    for (size_t i = 0; i < w.size(); ++i) w[i] = f(static_cast<float>(i) / kRate);
    return w;
}
void add(Wave& to, const Wave& from, float at, float gain) {
    const auto o = static_cast<size_t>(at * kRate);
    if (to.size() < o + from.size()) to.resize(o + from.size());
    for (size_t i = 0; i < from.size(); ++i) to[o + i] += from[i] * gain;
}
Wave finish(Wave w, float peak, bool loops = false) {
    float mean = 0, top = 1e-6f;
    for (float s : w) mean += s;
    mean /= static_cast<float>(w.size());
    for (float& s : w) { s -= mean; top = std::max(top, std::abs(s)); }
    for (float& s : w) s *= peak / top;
    const size_t edge = std::min<size_t>(w.size() / 4, 300);
    if (!loops)
        for (size_t i = 0; i < edge; ++i) {     // no clicks at either end
            if (i < 40) w[i] *= static_cast<float>(i) / 40;
            w[w.size() - 1 - i] *= static_cast<float>(i) / static_cast<float>(edge);
        }
    return w;
}
Wave seamless(Wave w, float overlap) {          // fold the tail over the start
    const auto n = static_cast<size_t>(overlap * kRate);
    for (size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        w[i] = w[i] * std::sqrt(t) + w[w.size() - n + i] * std::sqrt(1 - t);
    }
    w.resize(w.size() - n);
    return w;
}
float bump(float t, float in, float out, float length) {  // swell and fade
    return std::clamp(t / in, 0.0f, 1.0f) * std::clamp((length - t) / out, 0.0f, 1.0f);
}

// Wood, stone and hide: a click exciting a few ringing modes.
struct Mode { float hz, decay, gain; };
Wave strike(uint32_t seed, float seconds, std::initializer_list<Mode> modes, float click, float clickHz) {
    Noise n(seed);
    Band b;
    const float detune = n.range(0.94f, 1.06f);
    return make(seconds, [&, modes](float t) {
        float s = b(n(), clickHz, 1.2f) * std::exp(-t * 90) * click;
        for (const Mode& m : modes) s += std::sin(kTau * m.hz * detune * t) * std::exp(-t * m.decay) * m.gain;
        return s;
    });
}

// A throat: buzzing folds pushed through three formants. Everything that breathes is made of this.
struct Throat {
    float seconds;
    std::function<float(float)> pitch;          // of t in 0..1
    std::function<float(float)> loud;
    float formant[3], q;
    float rough = 0;                            // 0..1, growl
    float breath = 0.1f;
    float vibrato = 0;
};
Wave voice(uint32_t seed, const Throat& v) {
    Noise n(seed);
    Band f[3];
    Low wander;
    float phase = 0;
    return make(v.seconds, [&](float t) {
        const float u = t / v.seconds;
        const float drift = wander(n(), 6) * 14;
        const float hz = v.pitch(u) * (1 + 0.025f * drift + v.vibrato * std::sin(kTau * 5.5f * t));
        phase += hz / kRate;
        phase -= std::floor(phase);
        const float gate = 1 - v.rough * (0.5f + 0.5f * std::sin(kTau * 27 * t + 3 * drift));
        // A rounded pulse: fewer sharp partials than a sawtooth, less like a synthesiser.
        const float folds = std::exp(-7 * phase) * 2 - 0.55f + 0.3f * std::sin(kTau * phase);
        const float in = (folds * (1 - v.breath) + n() * v.breath) * gate;
        float s = in * 0.10f;
        constexpr float weight[3] = {1.0f, 0.65f, 0.35f};
        for (int i = 0; i < 3; ++i) s += f[i](in, v.formant[i], v.q) * weight[i];
        return s * v.loud(u);
    });
}
auto swell(float in, float out) {
    return [=](float u) { return std::min(1.0f, u / in) * std::min(1.0f, (1 - u) / out); };
}
// Straight lines between points.
auto line(std::initializer_list<std::pair<float, float>> points) {
    return [p = std::vector<std::pair<float, float>>(points)](float u) {
        for (size_t i = 1; i < p.size(); ++i)
            if (u <= p[i].first) return p[i - 1].second + (p[i].second - p[i - 1].second) * (u - p[i - 1].first) / (p[i].first - p[i - 1].first);
        return p.back().second;
    };
}

// The same throat with a tongue and lips to it. The formants glide from one syllable to the next, which is most of what makes it speech.
struct Speaker { float hz, size, breath; };     // size: of the head, 1 is a man's
Wave speak(uint32_t seed, Phrase words, const Speaker& who) {
    struct Shape { float f[3], loud[3]; };
    const auto shape = [](char v) -> Shape {
        switch (v) {
            case 'a': return {{740, 1130, 2500}, {1, 0.75f, 0.35f}};
            case 'e': return {{500, 1780, 2480}, {1, 0.55f, 0.40f}};
            case 'i': return {{300, 2180, 2900}, {1, 0.45f, 0.40f}};
            case 'o': return {{500, 860, 2450}, {1, 0.70f, 0.20f}};
            case 'u': return {{330, 780, 2300}, {1, 0.50f, 0.15f}};
            case 'r': return {{420, 1180, 1750}, {1, 0.50f, 0.25f}};
            default: return {{260, 1050, 2200}, {0.75f, 0.10f, 0.05f}};       // through the nose
        }
    };
    Noise n(seed);
    Band form[3], burst;
    Low wander;
    Shape now = shape(words[0].onset == 'y' ? 'i' : words[0].onset == 'w' ? 'u' : words[0].vowel);
    float phase = 0, tune = words[0].tune, loud = 0, air = 0, from = 0;
    size_t i = 0;
    const auto near = [](float ms) { return 1 - std::exp(-1000 / (ms * kRate)); };
    const float quick = near(7), glide = near(24), note = near(38);
    return make(lasts(words) + 0.05f, [&](float t) {
        while (i + 1 < words.size() && t >= from + words[i].length) from += words[i++].length;
        const Syllable& s = words[i];
        const float in = t - from, u = std::min(in / s.length, 1.0f);
        const bool last = i + 1 == words.size();
        // what the mouth is after at this moment
        float wantLoud = s.vowel == '.' ? 0.0f : s.weight * (s.vowel == 'm' ? 0.75f : 1.0f) * (1 - 0.40f * u) * (last ? std::clamp((1.02f - u) / 0.40f, 0.0f, 1.0f) : 1.0f);
        float wantAir = who.breath, pop = 0, popHz = 1800, shake = s.vowel == 'r' ? 0.85f : 0.0f;
        Shape want = shape(s.vowel);
        switch (s.onset) {
            case 'h': if (in < 0.065f) wantLoud *= 0.12f, wantAir = 0.75f; break;
            case 'm': case 'n': if (in < 0.070f) want = shape('m'), wantLoud *= 0.65f; break;
            case 'y': if (in < 0.045f) want = shape('i'); break;
            case 'w': if (in < 0.050f) want = shape('u'); break;
            case 'r': if (in < 0.080f) want = shape('r'), shake = 0.8f; break;
            case 'k': case 't': popHz = s.onset == 't' ? 3600.0f : 1.25f * want.f[1]; if (in < 0.040f) wantLoud = 0; else if (in < 0.062f) wantLoud *= 0.2f, pop = 1.0f; else if (in < 0.080f) wantAir = 0.5f; break;
            case 'b': case 'd': case 'g': popHz = s.onset == 'd' ? 3000.0f : s.onset == 'b' ? 700.0f : 1.2f * want.f[1]; if (in < 0.036f) want = shape('u'), wantLoud *= 0.22f; else if (in < 0.048f) pop = 0.5f; break;
            default: break;
        }
        loud += (wantLoud - loud) * quick, air += (wantAir - air) * quick, tune += (s.tune + s.slide * u - tune) * note;
        for (int k = 0; k < 3; ++k) now.f[k] += (want.f[k] - now.f[k]) * glide, now.loud[k] += (want.loud[k] - now.loud[k]) * glide;
        const float drift = wander(n(), 7) * 14;
        phase += who.hz * std::exp2(tune / 12) * (1 + 0.030f * drift) / kRate;
        phase -= std::floor(phase);
        const float folds = std::exp(-6 * phase) * 2 - 0.60f + 0.25f * std::sin(kTau * phase);
        const float flap = 1 - shake * (0.5f + 0.5f * std::sin(kTau * (24 + 2 * drift) * t));
        const float breath = n(), source = (folds * (1 - air) + breath * air * 0.7f) * flap * std::max(loud, air > 0.3f ? 0.5f * s.weight : 0.0f);
        float out = source * 0.06f;
        for (int k = 0; k < 3; ++k) out += form[k](source, now.f[k] * who.size, 5.0f + static_cast<float>(k)) * now.loud[k];
        return out + burst(breath * pop, popHz * who.size, 1.8f) * 0.5f;
    });
}

Wave drum(float hz, float decay, uint32_t seed) {
    Noise n(seed);
    Low skin;
    float phase = 0;
    return make(1.4f, [&](float t) {
        phase += hz * (1 + 0.9f * std::exp(-t * 38)) / kRate;
        return std::sin(kTau * phase) * std::exp(-t * decay) + 0.35f * std::sin(kTau * phase * 1.59f) * std::exp(-t * decay * 2.2f) + skin(n(), 1800) * std::exp(-t * 45) * 0.9f;
    });
}

Wave splash(float seconds, float body, uint32_t seed) {
    Noise n(seed);
    Band a, b;
    Wave w = make(seconds, [&](float t) {
        const float rush = std::exp(-t * 7) * std::min(1.0f, t * 60);
        return a(n(), 900 + 2600 * std::exp(-t * 9), 0.8f) * rush + b(n(), 320, 1) * std::exp(-t * 14) * body;
    });
    for (int i = 0; i < 14; ++i) {              // drops: short rising blips
        const float hz = n.range(500, 1500), len = n.range(0.03f, 0.07f);
        add(w, make(len, [&](float t) { return std::sin(kTau * hz * t * (1 + t * 9)) * std::sin(3.14159f * t / len); }), n.range(0.05f, seconds * 0.7f), n.range(0.05f, 0.2f));
    }
    return w;
}

Wave bird(uint32_t seed) {
    Noise n(seed);
    Wave w;
    float at = 0;
    const float base = n.range(2300, 3400);
    for (int i = 0, notes = 3 + static_cast<int>(n.range(0, 4)); i < notes; ++i) {
        const float len = n.range(0.06f, 0.16f), from = base * n.range(0.85f, 1.2f), to = from * n.range(0.8f, 1.3f);
        float phase = 0;
        add(w, make(len, [&](float t) {
            phase += (from + (to - from) * t / len) / kRate;
            return std::sin(kTau * phase) * std::sin(3.14159f * t / len);
        }), at, n.range(0.6f, 1.0f));
        at += len + n.range(0.03f, 0.10f);
    }
    return w;
}

// Several throats on one note, never quite together. Sung at half the rate: nothing in it lies above the seventh octave.
Wave choir(uint32_t seed, int throats, float seconds, float hz, std::initializer_list<float> vowel, float breath) {
    Noise n(seed);
    const std::vector<float> f(vowel);
    Wave half;
    for (int i = 0; i < throats; ++i) {
        const float own = hz * n.range(0.994f, 1.006f) * 2, scoop = n.range(0.94f, 0.98f), size = n.range(0.94f, 1.07f);
        add(half, voice(seed + 1 + static_cast<uint32_t>(i), {seconds / 2, line({{0, own * scoop}, {0.035f, own}, {1, own * 0.998f}}), swell(n.range(0.05f, 0.11f), 0.22f),
                                                              {f[0] * 2 * size, f[1] * 2 * size, f[2] * 2 * size}, 4.5f, 0.02f, breath, 0.0055f}), n.range(0, 0.05f), 1 / std::sqrt(static_cast<float>(throats)));
    }
    Wave w(half.size() * 2);
    for (size_t i = 0; i < half.size(); ++i) w[i * 2] = half[i], w[i * 2 + 1] = (half[i] + half[std::min(i + 1, half.size() - 1)]) * 0.5f;
    return w;
}

Wave together(std::initializer_list<Wave> parts) {
    Wave w;
    for (const Wave& p : parts) add(w, p, 0, 1);
    return w;
}

}  // namespace

std::array<int, static_cast<size_t>(S::Count)> buildSounds(engine::Mixer& mixer) {
    std::array<int, static_cast<size_t>(S::Count)> id{};
    auto put = [&](S s, Wave w, float peak, bool loops = false) { id[static_cast<size_t>(s)] = mixer.add(finish(std::move(w), peak, loops)); };

    // --- work
    for (uint32_t i = 0; i < 3; ++i)            // stone axe into green wood: a dull bite, the trunk answering
        put(static_cast<S>(static_cast<int>(S::Chop0) + static_cast<int>(i)),
            strike(10 + i, 0.32f, {{168, 26, 0.9f}, {417, 38, 0.6f}, {731, 55, 0.35f}, {1290, 80, 0.2f}}, 2.2f, 1700), 0.8f);
    {
        Noise n(20);
        Wave w = make(1.7f, [](float) { return 0.0f; });
        for (float t = 0.05f; t < 1.5f; t += n.range(0.02f, 0.13f) * (1.25f - t * 0.6f))   // fibres letting go, faster and faster
            add(w, strike(static_cast<uint32_t>(t * 9999), 0.09f, {{n.range(300, 900), 70, 0.8f}, {n.range(900, 2100), 110, 0.5f}}, 1.8f, n.range(1200, 3000)), t, 0.25f + t * 0.5f);
        Band b;
        float phase = 0;
        add(w, make(1.4f, [&](float t) {        // the groan of the trunk
            phase += (95 + 60 * t + 12 * std::sin(t * 31)) / kRate;
            phase -= std::floor(phase);
            return b(phase - 0.5f, 520 + 200 * t, 5) * bump(t, 0.4f, 0.3f, 1.4f);
        }), 0, 1.1f);
        put(S::Creak, std::move(w), 0.75f);
    }
    {
        Noise n(21);
        Low l;
        Band leaves;
        Wave w = make(2.0f, [&](float t) {
            return l(n(), 130) * std::exp(-t * 5) * 9 + leaves(n(), 2600 - 700 * t, 0.7f) * std::exp(-t * 2.6f) * std::min(1.0f, t * 12) * 0.9f;
        });
        add(w, drum(48, 5, 3), 0.02f, 1.2f);
        for (int i = 0; i < 12; ++i) add(w, strike(static_cast<uint32_t>(300 + i), 0.12f, {{n.range(250, 1100), 60, 0.7f}}, 1.6f, 2200), n.range(0.02f, 0.7f), 0.35f);
        put(S::Crash, std::move(w), 0.95f);
    }
    for (uint32_t i = 0; i < 2; ++i) {
        Noise n(30 + i);
        Band b;
        put(i ? S::Rustle1 : S::Rustle0, make(0.34f, [&](float t) { return b(n(), 3300 + 900 * std::sin(t * 40), 0.9f) * bump(t, 0.05f, 0.25f, 0.34f) * (0.6f + 0.4f * std::sin(t * 95)); }), 0.35f);
        put(i ? S::Knock1 : S::Knock0, strike(40 + i, 0.25f, {{1480, 42, 0.8f}, {2610, 60, 0.7f}, {4230, 85, 0.4f}, {610, 60, 0.4f}}, 1.6f, 3600), 0.6f);
        put(i ? S::Mallet1 : S::Mallet0, strike(50 + i, 0.28f, {{235, 32, 1}, {520, 48, 0.5f}, {980, 70, 0.2f}}, 1.1f, 900), 0.7f);
    }
    {
        Noise n(60);
        Band b;
        put(S::Cut, make(0.24f, [&](float t) { return b(n(), 1300 + 2400 * t / 0.24f, 1.6f) * bump(t, 0.06f, 0.1f, 0.24f); }), 0.35f);
        put(S::Whoosh, make(0.4f, [&](float t) { return b(n(), 500 + 1500 * std::sin(3.14159f * t / 0.4f), 2.2f) * std::sin(3.14159f * t / 0.4f); }), 0.5f);
        put(S::Hiss, make(2.2f, [&](float t) { return b(n(), 5200 - 1200 * t, 0.6f) * std::exp(-t * 1.6f) * std::min(1.0f, t * 25); }), 0.45f);
        Low l;
        put(S::Ignite, make(1.1f, [&](float t) { return l(n(), 260 + 900 * std::exp(-t * 4)) * bump(t, 0.12f, 0.8f, 1.1f); }), 0.7f);
    }
    for (uint32_t i = 0; i < 2; ++i) {          // a point goes into the soil, roots tear, crumbs fall
        Noise n(80 + i);
        Low deep;
        Band grit;
        Wave w = make(0.42f, [&](float t) { return deep(n(), 210) * std::exp(-t * 26) * 7 + grit(n(), 1500 - 1500 * t, 0.8f) * bump(t, 0.02f, 0.30f, 0.42f) * std::exp(-t * 7) * 0.9f; });
        for (int k = 0; k < 9; ++k) add(w, strike(800 + i * 20 + static_cast<uint32_t>(k), 0.05f, {{n.range(300, 700), 120, 0.3f}}, 1.2f, n.range(900, 2200)), n.range(0.10f, 0.36f), n.range(0.05f, 0.22f));
        put(i ? S::Dig1 : S::Dig0, std::move(w), 0.55f);
    }
    put(S::Splash, splash(0.7f, 0.8f, 61), 0.55f);
    put(S::SplashBig, splash(1.1f, 2.2f, 62), 0.75f);
    put(S::Thud, together({drum(105, 24, 5), strike(63, 0.2f, {{190, 40, 0.5f}}, 1.4f, 700)}), 0.75f);
    {
        Noise n(67);
        Low l, slow;
        put(S::Rumble, make(0.75f, [&](float t) { return l(n(), 150) * (0.6f + 1.5f * std::abs(slow(n(), 14)) * 6) * bump(t, 0.12f, 0.35f, 0.75f) * 5; }), 0.8f);
    }
    put(S::Clunk, strike(64, 0.4f, {{212, 22, 0.8f}, {388, 28, 0.6f}, {655, 42, 0.4f}}, 1.0f, 1100), 0.6f);
    put(S::Drop, strike(65, 0.22f, {{130, 38, 1}}, 1.4f, 480), 0.5f);
    put(S::Tap, strike(66, 0.12f, {{880, 70, 0.7f}, {1430, 90, 0.4f}}, 0.6f, 1800), 0.28f);

    // --- beasts
    put(S::Howl, voice(70, {3.4f, line({{0, 260}, {0.12f, 430}, {0.45f, 505}, {0.75f, 470}, {1, 330}}), swell(0.10f, 0.35f), {520, 980, 2400}, 5, 0, 0.05f, 0.012f}), 0.6f);
    put(S::Growl, voice(71, {1.3f, line({{0, 78}, {0.5f, 92}, {1, 66}}), swell(0.15f, 0.35f), {380, 820, 1900}, 2.5f, 0.75f, 0.30f, 0}), 0.8f);
    put(S::Roar, voice(72, {1.9f, line({{0, 105}, {0.2f, 165}, {0.6f, 130}, {1, 70}}), swell(0.08f, 0.5f), {520, 1050, 2300}, 2.2f, 0.65f, 0.38f, 0}), 0.95f);
    {
        Wave t = voice(73, {1.6f, line({{0, 330}, {0.15f, 520}, {0.5f, 610}, {0.8f, 560}, {1, 380}}), swell(0.05f, 0.3f), {900, 1750, 3100}, 2.5f, 0.25f, 0.12f, 0.03f});
        for (float& s : t) s = std::tanh(s * 5);
        add(t, voice(74, {1.8f, line({{0, 52}, {1, 40}}), swell(0.2f, 0.5f), {130, 300, 620}, 2, 0.5f, 0.2f, 0}), 0, 0.9f);
        put(S::Trumpet, std::move(t), 0.95f);
    }
    put(S::Bleat, voice(75, {0.55f, line({{0, 480}, {0.3f, 560}, {1, 400}}), swell(0.08f, 0.4f), {800, 1700, 2900}, 3, 0.35f, 0.15f, 0.02f}), 0.5f);
    put(S::Yelp, voice(76, {0.35f, line({{0, 640}, {0.2f, 900}, {1, 480}}), swell(0.06f, 0.5f), {900, 1900, 3000}, 3, 0.1f, 0.12f, 0}), 0.6f);

    // --- people
    put(S::Grunt0, voice(80, {0.26f, line({{0, 150}, {0.3f, 178}, {1, 115}}), swell(0.10f, 0.5f), {620, 1150, 2500}, 4, 0.15f, 0.2f, 0}), 0.5f);
    put(S::Grunt1, voice(81, {0.24f, line({{0, 225}, {0.3f, 262}, {1, 180}}), swell(0.10f, 0.5f), {680, 1300, 2700}, 4, 0.1f, 0.2f, 0}), 0.45f);
    put(S::Cry, voice(82, {0.95f, line({{0, 260}, {0.15f, 430}, {0.5f, 390}, {1, 210}}), swell(0.05f, 0.55f), {780, 1280, 2700}, 4, 0.2f, 0.15f, 0.02f}), 0.7f);
    {
        Wave w;
        for (int i = 0; i < 3; ++i)
            add(w, voice(83 + static_cast<uint32_t>(i), {0.62f, line({{0, 380}, {0.25f, 520}, {0.7f, 480}, {1, 370}}), swell(0.12f, 0.35f), {950, 1650, 3300}, 5, 0.08f, 0.08f, 0.03f}), static_cast<float>(i) * 0.78f, 1 - 0.15f * static_cast<float>(i));
        put(S::Baby, std::move(w), 0.45f);
    }
    {
        Wave cheer, lament;
        Noise n(90);
        for (uint32_t i = 0; i < 7; ++i) {
            const float hz = n.range(120, 270);
            add(cheer, voice(91 + i, {0.7f, line({{0, hz}, {0.25f, hz * 1.45f}, {1, hz * 1.1f}}), swell(0.08f, 0.45f), {600, 1050, 2600}, 4, 0.1f, 0.15f, 0.01f}), n.range(0, 0.12f), 0.5f);
        }
        constexpr float chord[] = {110, 130.8f, 164.8f, 220};    // a low hummed minor chord that sinks by a tone
        for (uint32_t i = 0; i < 8; ++i) {
            const float hz = chord[i % 4] * n.range(0.992f, 1.008f);
            add(lament, voice(100 + i, {6.5f, line({{0, hz}, {0.5f, hz}, {0.58f, hz * 0.891f}, {1, hz * 0.891f}}), swell(0.18f, 0.4f), {330, 760, 2200}, 4, 0, 0.05f, 0.008f}), n.range(0, 0.25f), 0.4f);
        }
        put(S::Cheer, std::move(cheer), 0.6f);
        put(S::Lament, std::move(lament), 0.6f);
    }

    // --- the tribe's music: a bone flute, frame drums and a horn
    {
        Noise n(110);
        Band air, chiff;
        float phase = 0;
        put(S::Flute, make(1.5f, [&](float t) {
            const float wave = 1 + 0.006f * std::sin(kTau * 5 * t) * std::min(1.0f, t * 2.5f) - 0.03f * std::exp(-t * 35);
            phase += kFluteHz * wave / kRate;
            const float env = std::min(1.0f, t * 22) * std::exp(-t * 1.1f) * std::min(1.0f, (1.5f - t) * 3);
            const float tone = std::sin(kTau * phase) + 0.22f * std::sin(kTau * 2 * phase) + 0.10f * std::sin(kTau * 3 * phase);
            return tone * env + air(n(), kFluteHz * 2, 3) * env * 0.9f + chiff(n(), 2600, 1) * std::exp(-t * 40) * 0.8f;
        }), 0.5f);
    }
    put(S::Drum, drum(92, 9, 120), 0.8f);
    put(S::DrumLow, drum(56, 5, 121), 0.95f);
    put(S::Horn, voice(122, {1.7f, line({{0, 118}, {0.1f, 146}, {0.9f, 147}, {1, 120}}), swell(0.10f, 0.35f), {420, 880, 1500}, 3, 0.05f, 0.05f, 0.004f}), 0.7f);
    put(S::Bird0, bird(130), 0.3f);
    put(S::Bird1, bird(137), 0.3f);
    {
        Wave w;
        float at = 0;
        for (float len : {0.28f, 0.14f, 0.55f}) {
            add(w, make(len, [&](float t) { return std::sin(kTau * 370 * t) * std::sin(3.14159f * t / len); }), at, 1);
            at += len + 0.13f;
        }
        put(S::Owl, std::move(w), 0.35f);
    }

    // --- what only the score needs. Breath, skin, bone and stone: nothing they could not have had
    {
        Noise n(150);
        Band air, chiff;
        float phase = 0;
        put(S::LongFlute, make(3.6f, [&](float t) {         // the same bone, blown long
            const float wave = 1 + 0.0065f * std::sin(kTau * 4.6f * t) * std::clamp((t - 0.35f) * 1.6f, 0.0f, 1.0f) - 0.035f * std::exp(-t * 30) + 0.002f * std::sin(t * 2.3f);
            phase += kFluteHz * wave / kRate;
            const float env = std::min(1.0f, t * 13) * (0.80f + 0.20f * std::sin(t * 1.7f + 0.6f)) * std::min(1.0f, (3.6f - t) * 1.2f);
            const float tone = std::sin(kTau * phase) + 0.26f * std::sin(kTau * 2 * phase) + 0.09f * std::sin(kTau * 3 * phase) + 0.04f * std::sin(kTau * 4 * phase);
            return tone * env + air(n(), kFluteHz * 2.02f, 2.2f) * env * 1.1f + chiff(n(), 2900, 0.9f) * std::exp(-t * 32) * 0.9f;
        }), 0.5f);
    }
    put(S::Men, choir(160, 5, 4.6f, 110, {430, 820, 2450}, 0.05f), 0.6f);
    put(S::Women, choir(170, 4, 4.6f, 220, {520, 1020, 2750}, 0.09f), 0.5f);
    {
        Wave w;
        Noise n(180);
        for (uint32_t i = 0; i < 7; ++i) {
            const float hz = n.range(118, 172);
            add(w, voice(181 + i, {0.42f, line({{0, hz * 1.25f}, {0.2f, hz * 1.32f}, {1, hz * 0.8f}}), swell(0.04f, 0.6f), {720, 1180, 2600}, 3.5f, 0.12f, 0.22f, 0}), n.range(0, 0.035f), 0.5f);
        }
        put(S::Shout, std::move(w), 0.7f);
    }
    {
        Wave w = drum(41, 2.6f, 190);                       // a mammoth's skin over a pit, beaten by three
        add(w, drum(58, 5, 191), 0.012f, 0.55f);
        add(w, drum(83, 8, 192), 0.021f, 0.35f);
        w.resize(static_cast<size_t>(1.4f * kRate));
        put(S::GreatDrum, std::move(w), 0.98f);
    }
    {
        Noise n(195);
        Wave w;
        for (int i = 0; i < 9; ++i) add(w, strike(static_cast<uint32_t>(400 + i), 0.05f, {{n.range(1900, 4200), 95, 0.8f}, {n.range(4200, 6800), 130, 0.4f}}, 0.8f, 4200), n.range(0, 0.07f), n.range(0.3f, 1));
        put(S::Rattle, std::move(w), 0.35f);
    }
    {
        Noise n(196);
        Band a, b;
        float turn = 0, phase = 0;
        put(S::Bullroarer, make(5.0f, [&](float t) {        // a blade of bone whirled on a cord: it climbs as it is swung faster, and beats once a turn
            const float fast = std::sin(3.14159f * std::min(t / 5.0f, 1.0f));
            turn += (1.3f + 2.4f * fast) / kRate;
            const float near = 0.5f + 0.5f * std::sin(kTau * turn), hz = (52 + 46 * fast) * (0.95f + 0.10f * near);
            phase += hz / kRate, phase -= std::floor(phase);
            const float buzz = std::exp(-5 * phase) * 2 - 0.4f;
            return (a(buzz, hz * 3.1f, 1.5f) + b(n(), hz * 6, 1.2f) * 0.5f) * (0.35f + 0.65f * near) * fast * fast;
        }), 0.6f);
    }
    put(S::Ring, make(3.2f, [](float t) {
        return 0.8f * std::sin(kTau * 440 * t) * std::exp(-t * 1.9f) + 0.42f * std::sin(kTau * 1212 * t) * std::exp(-t * 3.2f) + 0.20f * std::sin(kTau * 2371 * t) * std::exp(-t * 5.5f) + 0.12f * std::sin(kTau * 3920 * t) * std::exp(-t * 11);
    }), 0.45f);
    put(S::Drip, make(0.16f, [](float t) { return std::sin(kTau * (880 + 2600 * t) * t) * std::exp(-t * 34); }), 0.3f);
    {
        Noise n(198);
        Band a, b;
        put(S::Blow, make(0.75f, [&](float t) { const float e = bump(t, 0.07f, 0.45f, 0.75f); return (a(n(), 1500 + 600 * t, 0.8f) + b(n(), 5200, 0.9f) * 0.5f) * e * e * (0.85f + 0.15f * std::sin(t * 160)); }), 0.35f);
    }
    {
        // One man humming so low and so long that a second voice wakes above his own.
        Noise n(199);
        Band chest, whistle, mouth;
        float phase = 0;
        Wave half = make(5.0f, [&](float t) {
            const float u = t * 2;                          // at half the rate, like the choir
            phase += 110 * (1 + 0.003f * std::sin(u * 3.1f)) / kRate, phase -= std::floor(phase);
            const float folds = std::exp(-9 * phase) * 2 - 0.45f + n() * 0.05f;
            const float over = 110 * (8 + 2.0f * std::sin(u * 0.62f) + 1.0f * std::sin(u * 1.31f));
            return chest(folds, 330, 2) + whistle(folds, over, 14) * 0.55f + mouth(folds, 900, 2) * 0.25f;
        });
        Wave w(half.size() * 2);
        for (size_t i = 0; i < half.size(); ++i) w[i * 2] = half[i], w[i * 2 + 1] = (half[i] + half[std::min(i + 1, half.size() - 1)]) * 0.5f;
        put(S::DroneLoop, seamless(std::move(w), 1.2f), 0.5f, true);
    }

    // --- places
    {
        Noise n(140);
        Band a, b;
        Low gust;
        put(S::WindLoop, seamless(make(11, [&](float t) {
            const float g = std::clamp(0.55f + gust(n(), 0.5f) * 90, 0.15f, 1.3f) * (0.8f + 0.2f * std::sin(t * 0.9f));
            const float in = n();
            return a(in, 240 + 260 * g, 1.4f) * g + b(in, 700 + 500 * g, 4) * g * g * 0.25f;
        }), 1.5f), 0.6f, true);
    }
    {
        Noise n(141);
        Low rumble;
        Band air;
        Wave w = make(8, [&](float t) { return rumble(n(), 150) * 1.3f + air(n(), 900, 0.5f) * 0.10f * (1 + 0.5f * std::sin(t * 7)); });
        for (float t = 0.1f; t < 7.6f; t += n.range(0.02f, 0.28f)) {
            Band p;
            const float hz = n.range(1200, 5200), loud = std::pow(n.range(0.15f, 1), 3.0f);
            add(w, make(0.03f, [&](float x) { return p(n(), hz, 1.5f) * std::exp(-x * 220); }), t, loud * 2.2f);
        }
        put(S::FireLoop, seamless(std::move(w), 0.6f), 0.7f, true);
    }
    {
        Noise n(142);
        Band a, b;
        put(S::WaterLoop, seamless(make(9, [&](float t) {
            const float lap = 0.5f + 0.5f * std::sin(t * 1.9f + 0.8f * std::sin(t * 0.7f));
            return a(n(), 420 + 260 * lap, 0.9f) * (0.35f + lap * 0.65f) + b(n(), 1900, 1.2f) * lap * lap * 0.3f;
        }), 1.2f), 0.4f, true);
    }
    put(S::CricketLoop, make(6, [](float t) {
        float s = 0;
        for (int i = 0; i < 3; ++i) {           // three crickets, each counting for itself; whole cycles per loop
            const float beat = std::fmod(t * (i == 0 ? 1.5f : i == 1 ? 2.0f : 1.1666667f) + static_cast<float>(i) * 0.37f, 1.0f);
            const float hz = 4100 + 330 * static_cast<float>(i);
            if (beat < 0.4f) s += std::sin(kTau * hz * t) * std::pow(std::sin(kTau * beat * 5), 2.0f) * std::sin(3.14159f * beat / 0.4f) * (1 - 0.25f * static_cast<float>(i));
        }
        return s;
    }), 0.22f, true);
    return id;
}

Voices buildVoices(engine::Mixer& mixer) {
    static constexpr Speaker kThroats[3] = {{112, 1.0f, 0.10f}, {196, 1.16f, 0.14f}, {290, 1.36f, 0.12f}};
    static constexpr float kLoud[kSays] = {0.50f, 0.55f, 0.80f, 0.62f, 0.45f, 0.45f, 0.35f, 0.50f};
    Voices all;
    for (size_t who = 0; who < 3; ++who)
        for (int s = 0; s < kSays; ++s)
            for (int i = 0; i < phrasesOf(static_cast<Say>(s)); ++i)
                all[who][static_cast<size_t>(s)].push_back(mixer.add(finish(speak(400 + static_cast<uint32_t>(who) * 97 + static_cast<uint32_t>(s) * 13 + static_cast<uint32_t>(i), phraseOf(static_cast<Say>(s), i), kThroats[who]), kLoud[s])));
    return all;
}

}  // namespace game
