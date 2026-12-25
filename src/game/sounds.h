// Every sound in the game is synthesised here at start-up. There are no recordings.
#pragma once
#include <array>
#include <vector>
#include "engine/audio.h"
#include "game/tongue.h"

namespace game {

enum class S {
    Chop0, Chop1, Chop2, Creak, Crash, Rustle0, Rustle1, Knock0, Knock1, Cut, Mallet0, Mallet1, Dig0, Dig1, Splash, SplashBig, Whoosh, Thud, Clunk, Drop, Rumble,
    Howl, Growl, Roar, Trumpet, Bleat, Yelp, Grunt0, Grunt1, Cry, Baby, Cheer, Lament,
    Flute, Drum, DrumLow, Horn,
    LongFlute, Men, Women, Shout, GreatDrum, Rattle, Bullroarer, Ring /* a stalactite, struck */, Drip, Blow, DroneLoop,      // for the score
    Hiss, Ignite, Tap, Bird0, Bird1, Owl,
    WindLoop, FireLoop, WaterLoop, CricketLoop,
    Count
};

std::array<int, static_cast<size_t>(S::Count)> buildSounds(engine::Mixer& mixer);  // S -> the mixer's number
// What a man, a woman and a child say: the mixer's numbers, by throat and by Say, one for each phrase in tongue.cpp.
using Voices = std::array<std::array<std::vector<int>, kSays>, 3>;
Voices buildVoices(engine::Mixer& mixer);
constexpr float kFluteHz = 440;     // the note of S::Flute at pitch 1

}  // namespace game
