#version 450
#extension GL_GOOGLE_include_directive : require
#include "noise.glsl"
#include "pictures.glsl"
PICTURE(0, fontMap);
PICTURE(1, glyphMap);
PICTURE(2, minimap);   // rgba, already fogged, one texel per tile
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in vec4 vShape;                 // kind, radius, size
layout(location = 3) in vec2 vPos;
layout(location = 0) out vec4 oColor;                     // premultiplied

const vec3 INK = vec3(0.06, 0.04, 0.032);

// Signed distance in pixels to the quad's edge, corners rounded.
float box(float radius) {
    vec2 half_ = vShape.zw * 0.5, q = abs(vUv * vShape.zw - half_) - half_ + radius;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

void main() {
    int kind = int(vShape.x + 0.5);
    vec4 c = vColor;
    if (kind == 0) {
        c.a *= clamp(0.5 - box(min(vShape.y, min(vShape.z, vShape.w) * 0.5)), 0.0, 1.0);
    } else if (kind == 1) {
        c.a *= texture(AT(fontMap), vUv).r;
    } else if (kind == 2) {  // pigment dabbed on with a finger
        float grit = noise(vPos * 0.45);
        c.a *= texture(AT(glyphMap), vUv).r * (1.0 - 0.3 * smoothstep(0.62, 0.8, grit));
        c.rgb *= 0.82 + 0.36 * noise(vPos * 0.17 + 5.0);
    } else if (kind == 3) {  // a slab of dark stone, knapped round the edges
        float k = vShape.y / 10.0;
        vec2 at = vPos / max(k, 0.01);
        float chip = abs(noise(at * 0.055) - 0.5) * 9.0 + noise(at * 0.21) * 2.2;
        float d = box(vShape.y) + chip * min(k, min(vShape.z, vShape.w) / 80.0);
        float mottle = fbm(at * 0.035);
        vec3 stone = vec3(0.118, 0.098, 0.082) * (0.88 + 0.26 * smoothstep(0.25, 0.75, mottle)) + (noise(at * 0.35) - 0.5) * 0.022;
        float scratch = 1.0 - smoothstep(0.004, 0.02, abs(noise(vec2(at.x * 0.02 + at.y * 0.035, at.y * 0.012)) - 0.5));
        stone *= 1.0 - 0.25 * scratch * step(0.5, noise(at * 0.015 + 3.0));
        float lip = (1.0 - smoothstep(1.5 * k, 5.0 * k, -d));  // bevel catches the light from above
        stone = mix(stone, vUv.y + vUv.x * 0.3 < 0.6 ? vec3(0.36, 0.30, 0.23) : vec3(0.05, 0.038, 0.030), lip * 0.8);
        float line = abs(d + 7.5 * k + (noise(at * 0.12) - 0.5) * 2.5 * k) - (0.5 + noise(at * 0.045)) * k;
        stone = mix(stone, vec3(0.60, 0.43, 0.25), clamp(0.5 - line, 0.0, 1.0) * 0.55 * smoothstep(0.2, 0.45, noise(at * 0.04 + 8.0)));
        stone = mix(stone, INK, clamp(d + 2.2 * k, 0.0, 1.0));
        c.rgb *= stone;
        c.a *= clamp(0.5 - d, 0.0, 1.0);
    } else if (kind == 4) {
        c.rgb *= texture(AT(minimap), vUv).rgb * (0.92 + 0.16 * noise(vPos * 0.3));
        float d = min(min(vUv.x, 1.0 - vUv.x), min(vUv.y, 1.0 - vUv.y));
        float px = d / max(fwidth(d), 1e-5) + (noise(vPos * 0.11) - 0.5) * 1.8;
        c.rgb = mix(c.rgb, INK, 1.0 - smoothstep(1.4, 2.6, px));
    } else if (kind == 5) {  // one brush line round the box, swelling and thinning
        vec2 e = min(vUv, 1.0 - vUv) * vShape.zw;
        float d = min(e.x, e.y) + (noise(vPos * 0.06) - 0.5) * vShape.y * 0.9;
        float width = vShape.y * (0.6 + 0.8 * noise(vPos * 0.035 + 11.0));
        c.a *= clamp(width - d + 0.5, 0.0, 1.0) * clamp(d + vShape.y * 0.5 + 0.5, 0.0, 1.0);
        c.rgb *= 0.85 + 0.3 * noise(vPos * 0.3);
    } else if (kind == 6) {  // a finger's stroke of pigment: thick where it began, dry and streaky where it left, never quite inside its own edge
        float ra = vShape.y, rb = vShape.w, len = vShape.z, k = max(ra, rb);
        float d = length(vUv - vec2(clamp(vUv.x, 0.0, len), 0.0)) - mix(ra, rb, clamp(vUv.x / len, 0.0, 1.0));
        float f = 1.0 / max(k, 1.0);
        d += ((noise(vPos * 1.1 * f) - 0.5) * 0.52 + (noise(vPos * 3.4 * f + 9.0) - 0.5) * 0.40) * k;
        float grain = noise(vPos * 2.3 * f + 31.0) * 0.5 + noise(vPos * 6.5 * f + 3.0) * 0.5;
        float soft = max(0.75, k * 0.16);
        c.a *= smoothstep(soft, -soft, d) * mix(0.52, 1.0, smoothstep(0.22, 0.52, grain));
        c.rgb *= 0.80 + 0.40 * noise(vPos * 0.7 * f + 5.0);
    }
    oColor = vec4(c.rgb * c.a, c.a);
}
