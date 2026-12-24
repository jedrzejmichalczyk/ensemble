#include "engine/host.h"
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace engine {
namespace {
[[maybe_unused]] bool whole(float v) { return v == std::floor(v); }
}  // namespace

#ifdef __EMSCRIPTEN__
// The other half of these is in web/page.html.

// A page in the background gets no frames. It has one more turn when it goes there, to save: it may never come back.
EM_ASYNC_JS(void, hostNextFrame, (), {
    if (!document.hidden || Module.asleep) {
        const over = new AbortController();
        await new Promise((go) => {
            requestAnimationFrame(go);
            document.addEventListener("visibilitychange", go, {signal: over.signal});
        });
        over.abort();
    }
    Module.asleep = document.hidden;
    Module.onFrame?.();
});
EM_JS(void, hostPlaying, (int on), { Module.playing = !!on; });
EM_JS(int, hostMac, (), { return /Mac/.test(navigator.platform); });
EM_JS(int, hostFingers, (), { return Module.fingers ? 1 : 0; });

void nextFrame() { hostNextFrame(); }
void playing(bool on) { hostPlaying(on); }
bool macKeys() {
    static const bool mac = hostMac();
    return mac;
}
bool ctrlClicks() { return macKeys() && (SDL_GetModState() & SDL_KMOD_CTRL); }
bool fingers(const SDL_MouseWheelEvent&) { return hostFingers(); }
bool zoomHeld() { return SDL_GetModState() & (SDL_KMOD_GUI | SDL_KMOD_ALT | SDL_KMOD_CTRL); }

#else

void nextFrame() {}
void playing(bool) {}
bool ctrlClicks() { return false; }              // see SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK

#ifdef __APPLE__
bool macKeys() { return true; }
bool fingers(const SDL_MouseWheelEvent& e) { return e.x != 0 || !whole(e.y); }      // SDL rounds a wheel to whole steps here
#else
bool macKeys() { return false; }
// A wheel that turns smoothly sends fractions too, but fingers begin with small ones.
bool fingers(const SDL_MouseWheelEvent& e) { return !whole(e.x) || (!whole(e.y) && std::abs(e.y) < 1); }
#endif

#ifdef _WIN32
// A pinch on a Windows touchpad arrives as a turn of the wheel with Ctrl held, though nobody holds it.
static bool pinch = false;
static bool SDLCALL onMessage(void*, MSG* m) {
    if (m->message == WM_MOUSEWHEEL) pinch = (LOWORD(m->wParam) & MK_CONTROL) != 0;
    return true;
}
[[maybe_unused]] static const bool listening = (SDL_SetWindowsMessageHook(onMessage, nullptr), true);
bool zoomHeld() { return pinch || (SDL_GetModState() & (SDL_KMOD_ALT | SDL_KMOD_CTRL)); }
#else
bool zoomHeld() { return SDL_GetModState() & (SDL_KMOD_GUI | SDL_KMOD_ALT | SDL_KMOD_CTRL); }
#endif
#endif

}  // namespace engine
