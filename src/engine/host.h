// Where desktops and browsers differ: whose turn it is, how keys are named, and what a touchpad sends.
#pragma once
#include <SDL3/SDL.h>

namespace engine {

#ifdef __EMSCRIPTEN__
inline constexpr bool kBrowser = true;
#else
inline constexpr bool kBrowser = false;
#endif

void nextFrame();                                // a browser shows the picture and calls back for the next; nothing on a desktop
void playing(bool on);                           // whether closing the page would lose something, so that it asks first

bool macKeys();                                  // Cmd S rather than F5: without fn a Mac keyboard has no F keys
bool ctrlClicks();                               // Ctrl makes this left click a right one, and SDL does not know it

// Two fingers on a touchpad and the wheel of a mouse send the same event. Tells them apart as well as can be guessed.
bool fingers(const SDL_MouseWheelEvent& e);
bool zoomHeld();                                 // a key, or a pinch that pretends to be one, asks the wheel to zoom
// How far the land slides for one unit of the wheel, in heights of the picture, and the most for one event. A Mac and
// Linux count some 10 to 15 points of finger travel as a unit; Windows and browsers count a whole click, about 100.
#if defined(_WIN32) || defined(__EMSCRIPTEN__)
inline constexpr float kSlide = 0.45f, kSlideMost = 0.15f;
#else
inline constexpr float kSlide = 0.045f, kSlideMost = 1e9f;
#endif

}  // namespace engine
