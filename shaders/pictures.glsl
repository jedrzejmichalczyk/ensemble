// A texture to read from. Vulkan and Metal take the picture and the way to read it as one thing, browsers as two:
// there slot N becomes bindings 2N and 2N + 1, as SDL numbers them. Declare with PICTURE, read with texture(AT(name), uv).
#ifndef PICTURE
#ifdef BROWSER
#define PICTURE(N, name) layout(set = 2, binding = 2 * (N)) uniform texture2D name##_t; layout(set = 2, binding = 2 * (N) + 1) uniform sampler name##_s
#define AT(name) sampler2D(name##_t, name##_s)
#else
#define PICTURE(N, name) layout(set = 2, binding = N) uniform sampler2D name
#define AT(name) name
#endif
// Where on the sheet of cave paintings picture `glyph` has the spot `at`, 0..1 across and down: see glyphs.h.
vec2 onSheet(int glyph, vec2 at) { return (vec2(glyph % 8, glyph / 8) + at) / vec2(8.0, 10.0); }
#endif
