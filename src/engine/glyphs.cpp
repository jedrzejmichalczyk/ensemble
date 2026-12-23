#include "engine/glyphs.h"
namespace engine {
std::vector<uint8_t> rasteriseGlyphs(int columns) {  // placeholder: discs
    const int n = columns * kGlyphCell;
    std::vector<uint8_t> px(static_cast<size_t>(n) * static_cast<size_t>(n), 0);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const int dx = x % kGlyphCell - 64, dy = y % kGlyphCell - 64;
            if (dx * dx + dy * dy < 40 * 40) px[static_cast<size_t>(y * n + x)] = 255;
        }
    return px;
}
}  // namespace engine
