#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(set = 2, binding = 3) uniform sampler2D scene;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;   // light the air adds, and how much of what lies behind still comes through

float sunAt(vec3 p) {
    vec4 c = F.shadowProj * vec4(p, 1.0);
    vec2 uv = c.xy * vec2(0.5, -0.5) + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1.0;
    return texture(shadowMap, vec3(uv, c.z - 0.001));
}

void main() {
    float d = textureLod(scene, vUv, 0.0).a;
    if (d < -60.0 || F.focus.w < 0.0) { oColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec3 eye = toEye();
    vec2 px = (vUv - 0.5) * F.screen.xy * vec2(1.0, -1.0) / F.right.w;
    vec3 p = F.focus.xyz + F.right.xyz * px.x + F.up.xyz * px.y + eye * d;
    float t = F.sunDir.w, night = F.sunColor.w, base = F.air.w;
    float towards = max(dot(-F.sunDir.xyz, eye), 0.0);                 // mist is brightest against the light
    vec3 sun = F.sunColor.rgb * (0.30 + 1.5 * towards * towards) * (1.0 - 0.7 * clouds(p));

    vec3 glow = vec3(0.0);
    float through = 1.0;
    const float TOP = 5.0;
    const int STEPS = 18;
    float way = (base + TOP - p.y) / max(eye.y, 0.2);
    if (way > 0.0) {
        float ds = min(way, 14.0) / float(STEPS);
        float jitter = hash(gl_FragCoord.xy + 3.7);
        for (int i = 0; i < STEPS; ++i) {
            vec3 q = p + eye * ds * (float(i) + jitter);
            float high = max(q.y - base, 0.0);
            float drift = noise(q.xz * 0.19 + vec2(-t * 0.05, t * 0.02)) * 0.65 + noise(q.xz * 0.53 + vec2(-t * 0.09, 0.0) + q.y * 0.4) * 0.35;
            float thick = F.focus.w * exp(-high / 1.25) * smoothstep(0.22, 0.78, drift) * smoothstep(0.35, 0.8, texture(sightMap, q.xz / F.screen.z).g);
            float some = 1.0 - exp(-(thick + 0.006) * ds);
            glow += through * some * (F.air.rgb + sun * sunAt(q));
            through *= 1.0 - some;
        }
    }
    // the far side of the valley sinks into the air; what stands high rises out of it
    float far = 1.0 - exp(-max(-d + 4.0, 0.0) * 0.0105);
    far *= exp(-max(p.y - base - 3.0, 0.0) / 9.0);
    glow = mix(glow, F.air.rgb * 1.15 + sun * 0.20, far);
    through *= 1.0 - far;

    for (int i = 0; i < int(F.screen.w); ++i) {     // round every fire the smoke and damp are lit up
        vec3 to = F.lightPos[i].xyz - p;
        float along = dot(to, eye), aside = length(to - eye * along) / F.lightPos[i].w;
        glow += F.lightCol[i].rgb * exp(-aside * aside * 7.0) * 0.035 * smoothstep(-2.5, 1.0, along) * (0.6 + 6.0 * F.focus.w);
    }
    oColor = vec4(glow, through);
}
