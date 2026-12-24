// A small software mixer: one-shot voices, smoothly fading loops and a shared echo.
// It knows nothing of devices, so the same code feeds the speakers and a .wav file.
#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace engine {

using Wave = std::vector<float>;            // mono, kSampleRate
constexpr int kSampleRate = 44100;

class Mixer {
public:
    Mixer();
    int add(Wave wave);                     // returns its number; add everything before the first mix()

    struct Voice {
        float gain = 1;
        float pan = 0;                      // -1 left .. 1 right
        float pitch = 1;                    // playback speed
        float echo = 0;                     // 0..1, how much of it rolls back from the hills
        float delay = 0;                    // seconds from now
        float hold = 0;                     // let go after so many seconds; 0 lets it ring out
        int bus = 0;                        // 0 the world, 1 the score, 2 what answers the player: each can be faded as a whole
    };
    void play(int wave, const Voice& v);
    void loop(int wave, float gain, float pan = 0);  // a wave has one loop; it glides to the new loudness

    void fade(int bus, float to, float seconds);        // at 0 whatever still sounds there is forgotten; at once if there is no time

    void mix(float* stereo, int frames);    // interleaved, overwrites
    float volume = 0.8f;                    // read under the lock; change through setVolume
    void setVolume(float v);

private:
    struct Playing { int wave; Voice v; double at; float held = 0, left = 1; };
    struct Bus { float gain = 1, want = 1, step = 1; };
    struct Loop { int wave; float gain, pan, wantGain, wantPan; double at; };
    struct Comb { std::vector<float> line; size_t at = 0; float low = 0; };
    std::vector<Wave> waves_;
    std::vector<Playing> voices_;
    std::vector<Loop> loops_;
    std::array<std::array<Comb, 4>, 2> combs_;
    std::vector<float> send_;
    std::array<Bus, 3> bus_;
    float master_ = 0;
    std::mutex lock_;
};

// Sends a mixer to the default output. A computer without sound simply stays silent.
class Speakers {
public:
    explicit Speakers(Mixer& mixer);
    ~Speakers();
    Speakers(const Speakers&) = delete;
    Speakers& operator=(const Speakers&) = delete;

private:
    SDL_AudioStream* stream_ = nullptr;
    std::vector<float> buffer_;
    Mixer& mixer_;
};

bool saveWav(const std::string& path, const std::vector<float>& stereo);

}  // namespace engine
