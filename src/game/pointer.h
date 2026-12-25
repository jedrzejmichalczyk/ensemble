// The pointer of the mouse: a blade of flint with a handle of bone. What it looks like tells what a click would do there.
#pragma once
#include <SDL3/SDL_mouse.h>
#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <vector>

namespace game {

enum class Pointing : uint8_t { Plain, Own /* one of ours */, Take /* something to gather */, Strike /* somebody to go for */, Aim /* choosing where */, Count };

std::vector<uint8_t> paintPointer(Pointing what, int size);      // size x size pixels, four bytes each
glm::ivec2 tipOf(Pointing what, int size);                       // the pixel that points

class Pointer {
public:
    Pointer();
    ~Pointer();
    Pointer(const Pointer&) = delete;
    Pointer& operator=(const Pointer&) = delete;
    void show(Pointing what);
private:
    std::array<SDL_Cursor*, static_cast<size_t>(Pointing::Count)> cursors_{};
    Pointing now_ = Pointing::Count;
};

}  // namespace game
