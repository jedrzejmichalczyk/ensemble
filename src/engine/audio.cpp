#include "engine/audio.h"
#include <algorithm>
#include <cmath>

namespace engine {
namespace {
constexpr size_t kMaxVoices = 48;
constexpr float kRate = static_cast<float>(kSampleRate);

float sample(const Wave& w, double at, bool wrap) {
    const auto i = static_cast<size_t>(at);
    const float f = static_cast<float>(at - static_cast<double>(i));
    const float a = w[i], b = i + 1 < w.size() ? w[i + 1] : wrap ? w[0] : 0.0f;
    return a + (b - a) * f;
}
}  // namespace

Mixer::Mixer() {
    // Slightly different lengths left and right make the echo wide.
    constexpr int lengths[2][4] = {{2473, 3121, 3907, 4673}, {2557, 3041, 4013, 4801}};
    for (size_t c = 0; c < 2; ++c)
        for (size_t i = 0; i < 4; ++i) combs_[c][i].line.assign(static_cast<size_t>(lengths[c][i]), 0.0f);
}

int Mixer::add(Wave wave) {
    std::lock_guard hold(lock_);
    if (wave.empty()) wave.push_back(0);
    waves_.push_back(std::move(wave));
    return static_cast<int>(waves_.size()) - 1;
}

void Mixer::play(int wave, const Voice& v) {
    if (v.gain < 0.004f) return;
    std::lock_guard hold(lock_);
    if (voices_.size() >= kMaxVoices) {  // make room by dropping the faintest
        const auto faint = std::min_element(voices_.begin(), voices_.end(), [](const Playing& a, const Playing& b) { return a.v.gain < b.v.gain; });
        if (faint->v.gain > v.gain) return;
        voices_.erase(faint);
    }
    voices_.push_back({wave, v, 0});
}

void Mixer::loop(int wave, float gain, float pan) {
    std::lock_guard hold(lock_);
    for (Loop& l : loops_)
        if (l.wave == wave) { l.wantGain = gain; l.wantPan = pan; return; }
    if (gain > 0) loops_.push_back({wave, 0, pan, gain, pan, 0});
}

void Mixer::fade(int bus, float to, float seconds) {
    std::lock_guard hold(lock_);
    Bus& b = bus_[static_cast<size_t>(bus)];
    b.want = to, b.step = 1 / std::max(seconds * kRate, 1.0f);
    if (seconds > 0) return;
    b.gain = to;
    if (to <= 0) std::erase_if(voices_, [&](const Playing& p) { return p.v.bus == bus; });
}

void Mixer::setVolume(float v) {
    std::lock_guard hold(lock_);
    volume = v;
}

void Mixer::mix(float* out, int frames) {
    std::lock_guard hold(lock_);
    const auto n = static_cast<size_t>(frames);
    std::fill(out, out + n * 2, 0.0f);
    send_.assign(n, 0.0f);

    const float release = std::exp(-1 / (0.11f * kRate));
    for (Playing& p : voices_) {
        const Bus& bus = bus_[static_cast<size_t>(p.v.bus)];
        float loud = bus.gain;
        const Wave& w = waves_[static_cast<size_t>(p.wave)];
        const float angle = (std::clamp(p.v.pan, -1.0f, 1.0f) + 1) * 0.7853982f;
        const float left = std::cos(angle) * p.v.gain, right = std::sin(angle) * p.v.gain;
        size_t i = 0;
        if (p.v.delay > 0) {
            const auto wait = static_cast<size_t>(p.v.delay * kRate);
            i = std::min(n, wait);
            p.v.delay = wait > n ? p.v.delay - static_cast<float>(n) / kRate : 0;
        }
        for (; i < n && p.at < static_cast<double>(w.size() - 1); ++i, p.at += p.v.pitch) {
            if (p.v.hold > 0 && (p.held += 1 / kRate) > p.v.hold) p.left *= release;
            if (loud != bus.want) loud = loud < bus.want ? std::min(loud + bus.step, bus.want) : std::max(loud - bus.step, bus.want);
            const float s = sample(w, p.at, false) * p.left * loud;
            out[i * 2] += s * left;
            out[i * 2 + 1] += s * right;
            send_[i] += s * p.v.gain * p.v.echo;
        }
    }
    for (Bus& b : bus_) b.gain = b.gain < b.want ? std::min(b.gain + b.step * static_cast<float>(n), b.want) : std::max(b.gain - b.step * static_cast<float>(n), b.want);
    std::erase_if(voices_, [&](const Playing& p) { return p.left < 0.001f || bus_[static_cast<size_t>(p.v.bus)].gain <= 0 || p.at >= static_cast<double>(waves_[static_cast<size_t>(p.wave)].size() - 1); });

    const float glide = 1 - std::exp(-1.0f / (0.35f * kRate));
    for (Loop& l : loops_) {
        const Wave& w = waves_[static_cast<size_t>(l.wave)];
        for (size_t i = 0; i < n; ++i) {
            l.gain += (l.wantGain - l.gain) * glide;
            l.pan += (l.wantPan - l.pan) * glide;
            const float s = sample(w, l.at, true) * l.gain * 0.7071f;
            out[i * 2] += s * (1 - 0.7f * l.pan);
            out[i * 2 + 1] += s * (1 + 0.7f * l.pan);
            if (++l.at >= static_cast<double>(w.size())) l.at = 0;
        }
    }
    std::erase_if(loops_, [](const Loop& l) { return l.wantGain <= 0 && l.gain < 0.0005f; });

    for (size_t i = 0; i < n; ++i) {
        master_ += (volume - master_) * glide * 4;
        for (size_t c = 0; c < 2; ++c) {
            float wet = 0;
            for (Comb& k : combs_[c]) {
                float& cell = k.line[k.at];
                wet += cell;
                k.low += (cell - k.low) * 0.35f;                 // hills return the low notes best
                cell = send_[i] + k.low * 0.80f + 1e-18f;
                if (++k.at == k.line.size()) k.at = 0;
            }
            float& s = out[i * 2 + c];
            s = std::tanh((s + wet * 0.22f) * master_);          // loud moments bend instead of clipping
        }
    }
}

Speakers::Speakers(Mixer& mixer) : mixer_(mixer) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) { SDL_Log("No sound: %s", SDL_GetError()); return; }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kSampleRate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
        [](void* self, SDL_AudioStream* stream, int more, int) {
            auto& me = *static_cast<Speakers*>(self);
            const int frames = more / static_cast<int>(2 * sizeof(float)) + 1;
            if (more <= 0) return;
            me.buffer_.resize(static_cast<size_t>(frames) * 2);
            me.mixer_.mix(me.buffer_.data(), frames);
            SDL_PutAudioStreamData(stream, me.buffer_.data(), frames * static_cast<int>(2 * sizeof(float)));
        }, this);
    if (stream_) SDL_ResumeAudioStreamDevice(stream_);
    else SDL_Log("No sound: %s", SDL_GetError());
}

Speakers::~Speakers() {
    if (stream_) SDL_DestroyAudioStream(stream_);
}

bool saveWav(const std::string& path, const std::vector<float>& stereo) {
    SDL_IOStream* f = SDL_IOFromFile(path.c_str(), "wb");
    if (!f) return false;
    const auto bytes = static_cast<Uint32>(stereo.size() * 2);
    bool ok = SDL_WriteIO(f, "RIFF", 4) == 4 && SDL_WriteU32LE(f, 36 + bytes) && SDL_WriteIO(f, "WAVEfmt ", 8) == 8 &&
              SDL_WriteU32LE(f, 16) && SDL_WriteU16LE(f, 1) && SDL_WriteU16LE(f, 2) && SDL_WriteU32LE(f, kSampleRate) &&
              SDL_WriteU32LE(f, kSampleRate * 4) && SDL_WriteU16LE(f, 4) && SDL_WriteU16LE(f, 16) &&
              SDL_WriteIO(f, "data", 4) == 4 && SDL_WriteU32LE(f, bytes);
    for (float s : stereo) ok = ok && SDL_WriteS16LE(f, static_cast<Sint16>(std::clamp(s, -1.0f, 1.0f) * 32767));
    return SDL_CloseIO(f) && ok;
}

}  // namespace engine
