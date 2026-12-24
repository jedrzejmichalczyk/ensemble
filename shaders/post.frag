#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "pictures.glsl"
PICTURE(0, scene);
PICTURE(1, bloom);
PICTURE(2, air);
PICTURE(3, wide);
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

// A film curve: deep blacks, a long shoulder, so fire can be bright without the land being pale.
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

// Shade where surfaces close in on each other. Samples come in opposite pairs, so a plane never darkens itself.
float crevices(float d) {
    float turn = 6.2832 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))), sum = 0.0;
    vec2 unit = F.right.w / F.screen.xy;
    if (staged()) unit *= F.lens.y / max(F.lens.y - d, 0.5);
    float slack = 0.02 + 0.0010 * abs(d);      // half floats grow coarse far from the middle
    const int N = 9;
    for (int i = 0; i < N; ++i) {
        float r = 0.07 + 0.95 * pow((float(i) + 0.5) / float(N), 1.5), a = turn + float(i) * 2.39996;
        vec2 o = vec2(cos(a), sin(a)) * r * unit;
        float one = texture(AT(scene), vUv + o).a, two = texture(AT(scene), vUv - o).a;
        float h = 0.5 * (clamp(one, d - 7.0, d + 7.0) + clamp(two, d - 7.0, d + 7.0)) - d;
        if (staged()) {         // through a lens it is one over the distance that runs evenly along a plane
            float deep = max(F.lens.y - d, 0.3);
            h = deep - 2.0 / (1.0 / max(F.lens.y - one, 0.3) + 1.0 / max(F.lens.y - two, 0.3));
        }
        sum += clamp((h - slack) / (0.35 * r + 0.05), 0.0, 1.0) * (1.0 - smoothstep(1.2, 3.5, h));
    }
    return sum / float(N);
}

// Every great moment begins as a drawing on the wall and ends as one: charcoal round whatever stands before something else,
// manganese in the shade, ochre where it is warm, bare rock where it is bright.
vec3 drawn(vec3 c, float d) {
    vec2 w = vUv * vec2(F.screen.x / F.screen.y, 1.0) * 5.0, px = 1.6 / F.screen.xy * (F.screen.y / 900.0);
    vec3 big = noised(w * 0.9 + 3.0), mid = noised(w * vec2(2.2, 3.8) + 31.0), fine = noised(w * 11.0 + 7.0);
    vec3 rock = mix(vec3(0.42, 0.335, 0.25), vec3(0.66, 0.55, 0.42), smoothstep(0.2, 0.8, big.x * 0.65 + mid.x * 0.35));
    rock = mix(rock, vec3(0.50, 0.29, 0.16), smoothstep(0.52, 0.82, noise(w * 0.7 + 13.0)) * 0.5);
    rock *= 0.80 + dot(big.yz * 0.10 + mid.yz * 0.08 + fine.yz * 0.05, vec2(0.6, -0.8)) + 0.18 * fine.x + 0.14 * noise(w * 60.0);
    rock *= 0.62 + 0.55 * smoothstep(1.05, 0.15, length((vUv - 0.5) * vec2(1.25, 1.3)));        // by the light of one lamp
    float l = dot(c, vec3(0.3, 0.59, 0.11)), warm = smoothstep(0.03, 0.22, c.r - c.b), grain = noise(w * 26.0) * 0.6 + noise(w * 70.0) * 0.4;
    float dark = smoothstep(0.30, 0.06, l + (grain - 0.5) * 0.16), wash = smoothstep(0.62, 0.22, l + (grain - 0.5) * 0.30);
    vec3 pic = mix(rock, rock * vec3(0.86, 0.56, 0.36), wash * (0.35 + 0.45 * warm) * (0.5 + 0.5 * grain));
    pic = mix(pic, mix(vec3(0.075, 0.055, 0.050), vec3(0.36, 0.085, 0.035), warm), dark * (0.62 + 0.38 * smoothstep(0.25, 0.6, grain)));
    float line = 0.0;       // the coal follows the edge, pressed now harder, now lighter
    for (int i = 0; i < 4; ++i) {
        float a = float(i) * 0.7854 + 0.3;
        vec2 o = vec2(cos(a), sin(a)) * px * (1.0 + 1.4 * noise(w * 3.0));
        float far = max(F.lens.y - d, 0.5);
        float e = max(abs(textureLod(AT(scene), vUv + o, 0.0).a - d), abs(textureLod(AT(scene), vUv - o, 0.0).a - d)) / far;
        line = max(line, smoothstep(0.05, 0.22, e));
    }
    return mix(pic, vec3(0.055, 0.042, 0.040), line * smoothstep(0.15, 0.55, noise(w * 7.0) * 0.6 + grain * 0.4) * 0.85);
}

void main() {
    if (F.reel.y > 0.0 && abs(vUv.y - 0.5) > 0.5 - F.reel.y) { oColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    float night = F.sunColor.w;
    vec4 s = texture(AT(scene), vUv);
    vec3 c = s.rgb;
    float bright = dot(c, vec3(0.3, 0.6, 0.1));
    if (s.a > -60.0 && F.focus.w >= 0.0)      // portraits do without: the ground behind them is seen nearly edge on
        c *= mix(vec3(1.0), vec3(0.30, 0.31, 0.36), crevices(s.a) * (1.0 - smoothstep(0.6, 1.4, bright)));
    vec2 px = 2.0 / F.screen.xy;       // the march is dithered; four taps smooth it out
    vec4 haze = 0.25 * (texture(AT(air), vUv + px * vec2(0.9, 0.4)) + texture(AT(air), vUv + px * vec2(-0.4, 0.9))
                        + texture(AT(air), vUv + px * vec2(-0.9, -0.4)) + texture(AT(air), vUv + px * vec2(0.4, -0.9)));
    c = c * haze.a + haze.rgb;
    c += texture(AT(bloom), vUv).rgb * 0.22 + texture(AT(wide), vUv).rgb * mix(0.75, 1.3, night);   // a tight glow and a wide one

    c = film(c * mix(1.45, 1.75, night));
    c = pow(c, vec3(1.0 / 1.12));
    // little colour in the land, so that blood, ochre and fire have it to themselves
    float l = dot(c, vec3(0.3, 0.59, 0.11)), warm = smoothstep(0.04, 0.35, c.r - c.b);
    c = max(mix(vec3(l), c, mix(F.low.w, 1.04, warm)), 0.0);
    c *= mix(F.low.rgb, F.high.rgb, smoothstep(0.06, 0.50, l));     // cold shade, warm light, as the hour has it: see palette.h
    c = mix(c, c * c * (3.0 - 2.0 * c), F.high.w);
    if (F.reel.x < 1.0) {
        vec2 w = vUv * vec2(F.screen.x / F.screen.y, 1.0);
        float bristle = noise(vec2(w.x * 3.0 + w.y * 9.0, (w.y - w.x) * 40.0)) - 0.5, order = fbm(w * 2.6 + 5.0) * 0.75 + 0.45 * length((vUv - vec2(0.5, 0.55)) * vec2(1.1, 0.9)) + bristle * 0.10;
        float wet = (F.reel.x * 1.25 - 0.12) - order * 0.95;
        float alive = smoothstep(-0.02, 0.05, wet);
        c = mix(drawn(c, s.a), c, alive);
        c *= 1.0 - 0.35 * smoothstep(0.05, 0.0, abs(wet)) * step(0.001, F.reel.x);     // the wet edge of the brush
    }
    c += (hash(gl_FragCoord.xy + fract(F.sunDir.w) * 61.0) - 0.5) * 0.014;
    float v = length((vUv - 0.5) * vec2(1.12, 1.0));
    c *= mix(1.0, 0.58, smoothstep(0.40, 0.90, v));
    oColor = vec4(c * F.reel.z, 1.0);
}
