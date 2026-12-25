#include "engine/ui.h"
#include "engine/glyphs.h"
#include <stb_truetype.h>
#include <algorithm>
#include <cmath>

namespace engine {
using glm::vec2, glm::vec4;

namespace {
constexpr int kAtlas = 1024;
constexpr char32_t kFirst = 32, kLast = 383;  // Latin with diacritics, so translations have their letters
char32_t decode(std::string_view s, size_t& i) {  // UTF-8, malformed bytes become '?'
    const auto c = static_cast<unsigned char>(s[i++]);
    if (c < 0x80) return c;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1;
    if (extra < 0) return U'?';
    char32_t v = c & (0x3F >> extra);
    for (; extra && i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80; --extra) v = v << 6 | (static_cast<unsigned char>(s[i++]) & 0x3F);
    return extra ? U'?' : v;
}
}  // namespace

Ui::Ui(Gpu& gpu) : gpu_(gpu) {
    std::vector<uint8_t> pixels(static_cast<size_t>(kAtlas) * kAtlas * 2, 0);
    const char* files[] = {"fonts/Alegreya.ttf", "fonts/Almendra-Bold.ttf"};
    const float heights[] = {44, 56};
    for (int f = 0; f < 2; ++f) {
        const auto ttf = readData(files[f]);
        std::vector<stbtt_packedchar> packed(kLast - kFirst + 1);
        stbtt_pack_context pc;
        stbtt_PackBegin(&pc, pixels.data() + static_cast<size_t>(f) * kAtlas * kAtlas, kAtlas, kAtlas, 0, 2, nullptr);
        stbtt_PackSetSkipMissingCodepoints(&pc, 1);
        stbtt_PackFontRange(&pc, ttf.data(), 0, heights[f], kFirst, static_cast<int>(packed.size()), packed.data());
        stbtt_PackEnd(&pc);
        faces_[f].pixelHeight = heights[f];
        for (const stbtt_packedchar& c : packed) {
            const vec2 off(0, static_cast<float>(f) * kAtlas), dim(kAtlas, kAtlas * 2);
            faces_[f].chars.push_back({(vec2(c.x0, c.y0) + off) / dim, (vec2(c.x1, c.y1) + off) / dim,
                                       {c.xoff, c.yoff}, {c.xoff2 - c.xoff, c.yoff2 - c.yoff}, c.xadvance});
        }
    }
    atlas_ = gpu.texture(SDL_GPU_TEXTUREFORMAT_R8_UNORM, kAtlas, kAtlas * 2, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    gpu.upload(atlas_, pixels.data(), 1);
    const uint32_t sheet = kGlyphColumns * kGlyphCell;
    glyphs_ = gpu.texture(SDL_GPU_TEXTUREFORMAT_R8_UNORM, sheet, sheet, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    gpu.upload(glyphs_, rasteriseGlyphs(kGlyphColumns).data(), 1);
}

Ui::~Ui() {
    gpu_.release(atlas_);
    gpu_.release(glyphs_);
}

void Ui::begin(vec2, float scale) {
    verts_.clear();
    scale_ = scale;
}

void Ui::quad(vec2 a, vec2 b, vec2 ua, vec2 ub, vec4 color, vec4 shape) {
    const UiVertex v[4] = {{a, ua, color, shape}, {{b.x, a.y}, {ub.x, ua.y}, color, shape}, {b, ub, color, shape}, {{a.x, b.y}, {ua.x, ub.y}, color, shape}};
    for (int i : {0, 1, 2, 0, 2, 3}) verts_.push_back(v[i]);
}

void Ui::rect(vec2 p, vec2 s, vec4 c, float radius) { quad(p, p + s, {0, 0}, {1, 1}, c, {UiSolid, radius, s.x, s.y}); }
void Ui::frame(vec2 p, vec2 s, vec4 c, float width) { quad(p, p + s, {0, 0}, {1, 1}, c, {UiFrame, width, s.x, s.y}); }
void Ui::slab(vec2 p, vec2 s, vec4 tint) { quad(p, p + s, {0, 0}, {1, 1}, tint, {UiSlab, 10 * scale_, s.x, s.y}); }

void Ui::glyph(int i, vec2 p, float size, vec4 c) {
    const vec2 cell(static_cast<float>(i % kGlyphColumns), static_cast<float>(i / kGlyphColumns));
    quad(p, p + size, cell / float(kGlyphColumns), (cell + 1.0f) / float(kGlyphColumns), c, {UiGlyph, 0, size, size});
}

void Ui::likeness(vec2 p, vec2 s, int cell, glm::ivec2 used, float light) {
    const vec2 sheet(kSheet * 2, kSheet), from = cell < 0 ? vec2(0) : vec2(kSheet + cell % kFaces * kFace, cell / kFaces * kFace), size = cell < 0 ? vec2(used) : vec2(kFace);
    const vec4 shape{UiLikeness, cell < 0 ? 0.0f : 1.0f, s.x, s.y};
    const auto corner = [&](float x, float y) { return UiVertex{p + s * vec2(x, y), (from + 0.5f + (size - 1.0f) * vec2(x, y)) / sheet, {x, y, light, 1}, shape}; };      // the colour says where in the frame this is
    for (const UiVertex& v : {corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 0), corner(1, 1), corner(0, 1)}) verts_.push_back(v);
}
void Ui::tusk(vec2 p, vec2 s, bool flip) { quad(p, p + s, {flip ? 1 : 0, 0}, {flip ? 0 : 1, 1}, {1, 1, 1, 1}, {UiTusk, 0, s.x, s.y}); }

void Ui::minimap(vec2 c, float half) {  // uv follow the dimetric camera: +x goes down-left, +z down-right
    const vec4 shape{UiMinimap, 0, half * 2, half}, white(1);
    // Camera right is (0.7, 0, -0.7): map (N, 0) lies to the right, (0, N) to the left, (0, 0) at the top.
    const UiVertex top{{c.x, c.y - half / 2}, {0, 0}, white, shape}, right{{c.x + half, c.y}, {1, 0}, white, shape};
    const UiVertex bottom{{c.x, c.y + half / 2}, {1, 1}, white, shape}, left{{c.x - half, c.y}, {0, 1}, white, shape};
    for (const UiVertex& v : {top, right, bottom, top, bottom, left}) verts_.push_back(v);
}

const Ui::Baked* Ui::baked(char32_t c, Font f) const {
    if (c < kFirst || c > kLast) c = U'?';
    return &faces_[static_cast<int>(f)].chars[c - kFirst];
}

float Ui::text(std::string_view s, vec2 pos, float px, vec4 color, Font f) {
    const float k = px / faces_[static_cast<int>(f)].pixelHeight;
    for (size_t i = 0; i < s.size();) {
        const Baked& b = *baked(decode(s, i), f);
        const vec2 a = pos + b.offset * k;
        if (b.size.x > 0) quad(a, a + b.size * k, b.uv0, b.uv1, color, {UiText, 0, b.size.x * k, b.size.y * k});
        pos.x += b.advance * k;
    }
    return pos.x;
}

float Ui::textWidth(std::string_view s, float px, Font f) const {
    float w = 0;
    for (size_t i = 0; i < s.size();) w += baked(decode(s, i), f)->advance;
    return w * px / faces_[static_cast<int>(f)].pixelHeight;
}

}  // namespace engine
