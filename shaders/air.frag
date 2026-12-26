#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
PICTURE(3, scene);
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;   // light the air adds, and how much of what lies behind still comes through

float sunAt(vec3 p) {
    vec4 c = F.shadowProj * vec4(p, 1.0);
    vec2 uv = c.xy * vec2(0.5, -0.5) + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1.0;
    return lightAt(vec3(uv, c.z - 0.001));
}

// A tableau: mist that lies on the plain, the shafts that people and beasts cut out of it, and the glow of fires.
// Haze over the distance is laid on by the surfaces themselves (throughAir).
void stageAir(float d) {
    vec2 px = (vUv - 0.5) * vec2(2.0, -2.0) * F.lens.x * vec2(F.screen.x / F.screen.y, 1.0);
    vec3 from = eyeAt(), ray = F.right.xyz * px.x + F.up.xyz * px.y - toEye();
    float deep = F.lens.y - d, stretch = length(ray);
    ray /= stretch;
    float way = min(deep * stretch, 95.0), t = F.sunDir.w, towards = max(dot(ray, F.sunDir.xyz), 0.0);
    vec3 sun = F.sunColor.rgb * (0.22 + 1.6 * pow(towards, 4.0)), glow = vec3(0.0);
    float through = 1.0, jitter = hash(gl_FragCoord.xy + 3.7);
    const int STEPS = 26;
    float before = 0.0;
    vec3 blur = F.right.xyz * (hash(gl_FragCoord.yx + 9.1) + hash(gl_FragCoord.xy + 5.3) - 1.0) * 0.55;      // the edge of a shadow in mist is soft, and all the more the nearer it passes
    for (int i = 0; i < STEPS; ++i) {       // short steps near the eye, long ones far away
        float u = (float(i) + 1.0) / float(STEPS), after = way * u * u, at = mix(before, after, jitter), ds = after - before;
        before = after;
        vec3 q = from + ray * at;
        float high = max(q.y - F.air.w, 0.0);
        float drift = noise(q.xz * 0.16 + vec2(-t * 0.06, t * 0.03)) * 0.65 + noise(q.xz * 0.45 + vec2(-t * 0.12, 0.0) + q.y * 0.5) * 0.35;
        float thick = F.focus.w * exp(-high / 0.85) * smoothstep(0.25, 0.80, drift) * smoothstep(1.5, 9.0, at);
        float some = 1.0 - exp(-thick * ds);
        glow += through * some * (F.air.rgb + sun * (at < 60.0 ? sunAt(q + blur) : 1.0));
        through *= 1.0 - some;
    }
    for (int i = 0; i < int(F.screen.w); ++i) {
        vec3 to = F.lightPos[i].xyz - from;
        float along = clamp(dot(to, ray), 0.0, way), aside = length(to - ray * along) / F.lightPos[i].w;
        glow += F.lightCol[i].rgb * exp(-aside * aside * 9.0) * 0.040;
    }
    oColor = vec4(glow, through);
}

void main() {
    float d = textureLod(AT(scene), vUv, 0.0).a;
    if (!sound(d)) d = NO_AIR;
    if (staged()) { stageAir(d); return; }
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
    vec2 gale = normalize(vec2(1.0, 0.18)), aslant = vec2(-gale.y, gale.x);      // as the flakes fly, see Camp::snowfall
    const int STEPS = 18;
    float way = (base + TOP - p.y) / max(eye.y, 0.2);
    if (way > 0.0) {
        float ds = min(way, 14.0) / float(STEPS);
        float jitter = hash(gl_FragCoord.xy + 3.7);
        for (int i = 0; i < STEPS; ++i) {
            vec3 q = p + eye * ds * (float(i) + jitter);
            float high = max(q.y - base, 0.0);
            float drift = noise(q.xz * 0.19 + vec2(-t * 0.05, t * 0.02)) * 0.65 + noise(q.xz * 0.53 + vec2(-t * 0.09, 0.0) + q.y * 0.4) * 0.35;
            float thick = F.focus.w * exp(-high / 1.25) * smoothstep(0.22, 0.78, drift) * smoothstep(0.35, 0.8, texture(AT(sightMap), q.xz / F.screen.z).g);
            if (F.lens.y > 0.01) {      // a storm: snow torn off the drifts goes by in veils, and between them one can see for a moment
                vec2 blown = vec2(dot(q.xz, gale) - t * 6.5, dot(q.xz, aslant));
                float veil = noise(blown * vec2(0.13, 0.42) + vec2(q.y * 0.30, noise(q.xz * 0.35) * 0.8)) * 0.62 + noise(blown * vec2(0.42, 1.7) + vec2(t * 0.8, q.y * 0.9)) * 0.38;
                thick += F.lens.y * (0.025 + 0.42 * smoothstep(0.42, 0.72, veil) * exp(-max(q.y - base - 0.8, 0.0) / 2.0)) * smoothstep(0.35, 0.8, texture(AT(sightMap), q.xz / F.screen.z).g);
            }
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
