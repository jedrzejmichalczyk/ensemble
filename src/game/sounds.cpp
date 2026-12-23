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
    float low = 0, band = 0;
    float operator()(float in, float hz, float q) {
        const float g = std::tan(3.14159265f * std::min(hz, kRate * 0.45f) / kRate), k = 1 / q;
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

}  // namespace game
