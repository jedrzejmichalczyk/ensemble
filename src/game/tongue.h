// How people speak. Nobody knows what they said any more; this is only the breath and the tune of it, a few words of a tongue of their
// own, made of the simplest things a mouth can do. The same syllables make the sound (sounds.cpp) and move the lips (poses.cpp).
#pragma once
#include <cstdint>
#include <span>

namespace game {

struct Syllable {
    char onset;             // what it begins with: h m n k t b d g y w r, or ' ' for nothing
    char vowel;             // a e i o u, m hummed, r rolled, . a breath's silence
    float tune, slide;      // semitones above the speaker's own note where it begins, and how far it goes from there
    float length, weight;   // seconds, 0..1
};
using Phrase = std::span<const Syllable>;

// Chosen, given something to do, sent to fight, chosen once too often; hurt, freezing, woken; and what is said round a fire.
enum class Say { Chosen, Yes, Fight, Enough, Sore, Cold, Sleepy, Chat, Count };
constexpr int kSays = static_cast<int>(Say::Count);

int phrasesOf(Say s);
Phrase phraseOf(Say s, int which);      // which: any number, they come round again
float lasts(Phrase p);

struct Mouth { float open, wide; };     // 0..1, and from -1 pursed to 1 drawn out
Mouth mouthAt(Phrase p, float t);

struct Speech {                          // somebody saying something
    uint32_t who = 0;                   // the number of an Id
    Say say = Say::Chosen;
    int which = 0;
    float pitch = 1;                    // everybody has a voice of their own; a higher one is quicker as well
    float age = 99;                     // seconds since the first sound
    bool on() const { return who && age * pitch < lasts(phraseOf(say, which)); }
    Mouth mouth() const { return on() ? mouthAt(phraseOf(say, which), age * pitch) : Mouth{0, 0}; }
};

}  // namespace game
