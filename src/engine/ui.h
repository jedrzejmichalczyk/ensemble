// Immediate-mode 2D drawing for the interface: painted panels, text and pictographs.
#pragma once
#include <glm/glm.hpp>
#include <string_view>
#include <vector>
#include "engine/gpu.h"

namespace engine {

struct UiVertex {
    glm::vec2 pos;      // pixels, origin top left
    glm::vec2 uv;       // atlas, or 0..1 inside the shape
    glm::vec4 color;    // straight alpha
    glm::vec4 shape;    // x = UiKind, y = corner radius px, zw = size px
};
enum UiKind { UiSolid = 0, UiText, UiGlyph, UiSlab, UiMinimap, UiFrame, UiStroke, UiLikeness, UiTusk };

enum class Font { Body, Title };

class Ui {
public:
    explicit Ui(Gpu& gpu);
    ~Ui();
    void begin(glm::vec2 screen, float scale);          // scale: UI size relative to 1080p; all inputs below are pixels
    float scale() const { return scale_; }

    void rect(glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius = 0);
    void frame(glm::vec2 pos, glm::vec2 size, glm::vec4 color, float width);       // hand-drawn outline
    void slab(glm::vec2 pos, glm::vec2 size, glm::vec4 tint = {1, 1, 1, 1});       // chipped stone / hide panel
    void glyph(int index, glm::vec2 pos, float size, glm::vec4 color);             // pictograph, see glyphs.h
    void likeness(glm::vec2 pos, glm::vec2 size, int cell, glm::ivec2 used, float light = 1);    // a portrait: cell -1 the large one, of which `used` pixels are painted
    void tusk(glm::vec2 pos, glm::vec2 size, bool flip);       // carved ivory, curving up round a corner
    void minimap(glm::vec2 center, float halfWidth);    // map turned 45 degrees: a diamond 2*halfWidth wide, halfWidth tall
    // Returns the pen position after the text. pos = left end of the baseline.
    float text(std::string_view s, glm::vec2 pos, float px, glm::vec4 color, Font font = Font::Body);
    float textWidth(std::string_view s, float px, Font font = Font::Body) const;
    // Pigment put on with a finger, see letters.cpp. px is the height of the letters; pos as for text. Latin letters, digits and , . ' - only.
    void stroke(glm::vec2 a, glm::vec2 b, float ra, float rb, glm::vec4 color);
    float painted(std::string_view s, glm::vec2 pos, float px, glm::vec4 color, float weight = 1);
    float paintedWidth(std::string_view s, float px) const;

    const std::vector<UiVertex>& vertices() const { return verts_; }
    const Texture& atlas() const { return atlas_; }     // R8, fonts
    const Texture& glyphs() const { return glyphs_; }   // R8, 8x8 cells, also painted on the cave wall
    static constexpr int kGlyphColumns = 8;
    // All portraits lie on one sheet, twice as wide as high: the large one on the left half, on the right small faces.
    static constexpr int kSheet = 1024, kFace = 128, kFaces = kSheet / kFace;

private:
    void quad(glm::vec2 a, glm::vec2 b, glm::vec2 uva, glm::vec2 uvb, glm::vec4 color, glm::vec4 shape);
    struct Baked { glm::vec2 uv0, uv1, offset, size; float advance; };
    struct Face { std::vector<Baked> chars; float pixelHeight = 0; };
    const Baked* baked(char32_t c, Font f) const;
    Gpu& gpu_;
    Texture atlas_, glyphs_;
    Face faces_[2];
    std::vector<UiVertex> verts_;
    float scale_ = 1;
};

}  // namespace engine
