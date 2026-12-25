#version 450
#extension GL_GOOGLE_include_directive : require
#include "noise.glsl"
#include "pictures.glsl"
PICTURE(0, fontMap);
PICTURE(1, glyphMap);
PICTURE(2, minimap);   // rgba, already fogged, one texel per tile
PICTURE(3, likeness);  // portraits, see Ui::likeness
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
    } else if (kind == 7) {  // a portrait; its colour says where in the frame this is
        vec2 at = vColor.rg, q = abs(at - 0.5) * vShape.zw;
        vec3 pic = texture(AT(likeness), vUv).rgb;
        if (vShape.y > 0.5) {       // a small one is shrunk: four spots of it make one pixel
            vec2 d = fwidth(vUv) * 0.27;
            pic = 0.25 * (texture(AT(likeness), vUv + d).rgb + texture(AT(likeness), vUv - d).rgb + texture(AT(likeness), vUv + vec2(d.x, -d.y)).rgb + texture(AT(likeness), vUv + vec2(-d.x, d.y)).rgb);
        }
        float k = vShape.z / 200.0, round_ = vShape.y > 0.5 ? vShape.z * 0.16 : 16.0 * k;
        float d = length(max(q - vShape.zw * 0.5 + round_, 0.0)) - round_;
        d = max(d, max(q.x - vShape.z * 0.5, q.y - vShape.w * 0.5));
        if (vShape.y < 0.5) {       // set into the stone: the edge is chipped and throws its shade on the picture
            d += (noise(vPos / k * 0.11) - 0.35) * 5.0 * k;
            pic *= mix(0.25, 1.0, smoothstep(0.0, 13.0 * k, -d + (at.y - 0.12) * 10.0 * k));
            pic = mix(pic, INK, clamp(d + 1.6 * k, 0.0, 1.0));
        }
        c = vec4(pic * vColor.b, clamp(0.5 - d, 0.0, 1.0));
    } else if (kind == 8) {  // a tusk set upright beside a portrait: thick at the root below, bowed outwards, its tip leaning over the picture
        vec2 p = vUv * vShape.zw;
        float k = vShape.w / 250.0, best = 1e9, at = 0.0, thick = 1.0, side = 0.0;
        vec2 a = vec2(0.50, 0.985), b = vec2(-0.10, 0.62), e = vec2(0.02, 0.10), g = vec2(0.92, 0.035), was = a * vShape.zw;
        for (int i = 1; i <= 14; ++i) {
            float t = float(i) / 14.0, u = 1.0 - t;
            vec2 now = (u * u * u * a + 3.0 * u * u * t * b + 3.0 * u * t * t * e + t * t * t * g) * vShape.zw, way = now - was;
            float h = clamp(dot(p - was, way) / dot(way, way), 0.0, 1.0), along = (float(i) - 1.0 + h) / 14.0;
            float r = mix(11.5, 1.2, pow(along, 1.35)) * k, l = length(p - was - way * h) - r;
            if (l < best) best = l, at = along, thick = r, side = dot(p - was - way * h, normalize(vec2(-way.y, way.x))) / r;
            was = now;
        }
        float shade_ = clamp(1.0 - best / 7.0 / k, 0.0, 1.0) * 0.55, inside_ = clamp(0.5 - best, 0.0, 1.0);
        float lit = clamp(0.62 - 0.55 * side, 0.0, 1.0);
        vec3 ivory = mix(vec3(0.38, 0.27, 0.16), vec3(0.93, 0.85, 0.68), smoothstep(0.05, 0.85, lit)) * (0.86 + 0.24 * noise(vec2(at * 34.0, side * 2.0 + 5.0)));
        ivory *= 1.0 - 0.45 * smoothstep(0.58, 0.72, noise(vec2(at * 7.0, side * 9.0) + 3.0)) * smoothstep(0.25, 0.0, at);
        for (int i = 0; i < 3; ++i) {       // rings cut into it and rubbed with ochre
            float ring = abs(at - 0.34 - 0.028 * float(i)) * 14.0;
            ivory = mix(ivory, vec3(0.42, 0.13, 0.06), smoothstep(0.13, 0.08, ring) * 0.85);
        }
        float bound = smoothstep(0.155, 0.145, at) * smoothstep(0.020, 0.030, at);       // sinew round the root
        ivory = mix(ivory, vec3(0.30, 0.20, 0.12) * (0.45 + 0.9 * abs(fract(at * 62.0 + side * 0.35) - 0.5) * 2.0) * (0.5 + 0.7 * lit), bound);
        ivory = mix(ivory, INK, clamp(best + 1.5 * k, 0.0, 1.0));
        c = vec4(ivory * inside_ / max(inside_ + shade_ * (1.0 - inside_), 1e-3), inside_ + shade_ * (1.0 - inside_));
    }
    oColor = vec4(c.rgb * c.a, c.a);
}
