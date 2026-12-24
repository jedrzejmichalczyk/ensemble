#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "cover.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vColor;
layout(location = 3) in vec3 vRest;
layout(location = 4) flat in int vStuff;
layout(std140, set = 3, binding = 1) uniform Person {
    vec4 dye[8];        // by stuff: skin, hair, fur, hide, bone, eye, pigment, plain
    vec4 look;          // x face paint, y body paint, z grime, w brightness
    vec4 origin;        // w = seed
    vec4 params;        // y opacity
} P;
layout(location = 0) out vec4 oColor;

const int SKIN = 0, HAIR = 1, FUR = 2, HIDE = 3, BONE = 4, EYE = 5, PIGMENT = 6, PELT = 8, SHAG = 9, WET = 10;
const vec3 CHIN = vec3(0.0, 0.932, 0.022);

// A stroke of pigment laid on with fingers: solid in the middle, broken where the skin is rough.
float dab(float d, vec2 at) {
    float ragged = (noise(at * 260.0) - 0.5) * 0.0030 + (noise(at * 900.0) - 0.5) * 0.0014;
    return (1.0 - smoothstep(-0.0006, 0.0010, d + ragged)) * (0.72 + 0.28 * smoothstep(0.25, 0.6, noise(at * 420.0 + 7.0)));
}
float bar(vec2 p, vec2 a, vec2 b, float r) { return segment(p, a, b) - r; }

float print(vec2 p) {   // an open hand
    float d = length(p * vec2(1.0, 0.92)) - 0.0165;
    d = min(d, bar(p, vec2(-0.012, 0.010), vec2(-0.019, 0.036), 0.0046));
    d = min(d, bar(p, vec2(-0.004, 0.014), vec2(-0.006, 0.044), 0.0048));
    d = min(d, bar(p, vec2(0.004, 0.014), vec2(0.007, 0.042), 0.0047));
    d = min(d, bar(p, vec2(0.011, 0.010), vec2(0.019, 0.033), 0.0043));
    return min(d, bar(p, vec2(-0.012, -0.004), vec2(-0.030, 0.008), 0.0050));
}

vec3 firelight(vec3 p, vec3 n) {    // as pointLights, but modelling the form more strongly
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(F.screen.w); ++i) {
        vec3 d = F.lightPos[i].xyz - p;
        float k = clamp(1.0 - length(d) / F.lightPos[i].w, 0.0, 1.0);
        sum += F.lightCol[i].rgb * k * k * (0.10 + 0.86 * smoothstep(-0.10, 0.95, dot(n, normalize(d))));
    }
    return sum;
}

void main() {
    thin(P.params.y);

    vec3 n = normalize(vNormal), view = normalize(cross(F.right.xyz, F.up.xyz)), r = vRest;
    float close = smoothstep(120.0, 420.0, F.right.w);       // fine detail only where there are pixels for it
    vec4 dyed = clamp(vColor, 0.0, 1.0);      // the middle of a pixel may lie beside a sliver of fur, and what is guessed there can be anything
    float open = dyed.a, night = F.sunColor.w;
    vec3 albedo = dyed.rgb * P.dye[vStuff == PELT || vStuff == SHAG ? FUR : clamp(vStuff, 0, 7)].rgb;
    vec2 flat_ = abs(n.y) > 0.75 ? r.xz : r.xy + vec2(r.z * 0.8, r.z * 0.3);
    float rough = 0.6, gloss = 0.06, power = 18.0, soft = 0.0, rim = 0.35;

    if (vStuff == SKIN) {
        vec3 f = r - CHIN;
        vec2 face = vec2(abs(f.x), f.y);
        bool onFace = f.y > -0.03 && f.z > -0.035, front = f.z > 0.0;
        // blood under the skin, dust on top of it
        float blotch = fbm(flat_ * 26.0 + P.origin.w * 9.0);
        albedo *= 0.90 + 0.20 * blotch;
        albedo = mix(albedo, albedo * vec3(1.10, 0.86, 0.80), smoothstep(0.55, 0.8, noise(flat_ * 40.0 + 3.0)) * 0.22);
        float dirt = smoothstep(0.42, 0.80, fbm(flat_ * 17.0 + 20.0 + P.origin.w * 5.0)) * P.look.z + smoothstep(0.75, 0.15, open) * 0.35 * P.look.z;
        albedo = mix(albedo, vec3(0.115, 0.080, 0.055), clamp(dirt, 0.0, 0.8) * 0.62);
        albedo *= mix(vec3(0.60, 0.48, 0.44), vec3(1.0), smoothstep(0.05, 0.85, open));
        mat2 turn = mat2(0.80, 0.60, -0.60, 0.80);
        vec3 pores = noised(turn * flat_ * 420.0), lines = noised(turn * flat_ * 110.0 + 5.0);
        n = normalize(n + (F.right.xyz * (pores.y * 0.045 + lines.y * 0.040) + F.up.xyz * (pores.z * 0.045 + lines.z * 0.040)) * close);
        gloss = 0.22, power = 26.0, soft = 1.0, rim = 0.5;

        vec3 pigment = P.dye[PIGMENT].rgb * 0.72, soot = vec3(0.022, 0.018, 0.017), clay = vec3(0.60, 0.55, 0.46);
        int style = int(P.look.x);
        if (onFace && front && style > 0) {
            vec2 eye = face - vec2(0.029, 0.1005);
            if (style == 1) {           // a band of ochre from temple to temple, soot in the sockets
                albedo = mix(albedo, pigment, dab(abs(f.y - 0.099) - 0.0155 + 0.05 * max(face.x - 0.045, 0.0), f.xy));
                albedo = mix(albedo, soot, dab(length(eye * vec2(0.72, 1.15)) - 0.0115, f.xy));
            } else if (style == 2) {    // soot across the eyes, running down in points
                float drip = 0.016 * smoothstep(0.35, 1.0, abs(sin(f.x * 150.0 + 0.9)));
                float d = max(f.y - 0.1125, 0.0905 - drip - f.y);
                albedo = mix(albedo, soot, dab(d, f.xy));
                albedo = mix(albedo, pigment, dab(bar(f.xy, vec2(0.0, 0.030), vec2(0.0, 0.004), 0.0042), f.xy));
            } else if (style == 3) {    // three fingers drawn down each cheek
                float d = min(bar(face, vec2(0.026, 0.080), vec2(0.024, 0.040), 0.0030), bar(face, vec2(0.036, 0.081), vec2(0.034, 0.046), 0.0032));
                d = min(d, bar(face, vec2(0.0455, 0.080), vec2(0.044, 0.054), 0.0030));
                albedo = mix(albedo, pigment, dab(d, f.xy));
                albedo = mix(albedo, pigment, dab(bar(f.xy, vec2(0.0, 0.168), vec2(0.0, 0.124), 0.0046), f.xy));
            } else if (style == 4) {    // white clay dotted over the brow, a line down the nose and chin
                float d = 1.0;
                for (int i = 0; i < 5; ++i) d = min(d, length(face - vec2(0.008 + 0.0105 * float(i), 0.1335 - 0.0012 * float(i * i) * 0.5)) - 0.0030);
                for (int i = 0; i < 4; ++i) d = min(d, length(face - vec2(0.022 + 0.0085 * float(i), 0.0815 + 0.0008 * float(i * i))) - 0.0024);
                d = min(d, bar(f.xy, vec2(0.0, 0.028), vec2(0.0, 0.006), 0.0022));
                albedo = mix(albedo, clay, dab(d, f.xy));
                albedo = mix(albedo, pigment, dab(bar(f.xy, vec2(0.0, 0.112), vec2(0.0, 0.072), 0.0034), f.xy));
            } else if (style == 5) {    // half the face given to the dark
                albedo = mix(albedo, soot, dab(-f.x + 0.0015 + 0.004 * sin(f.y * 90.0), f.xy) * 0.94);
                albedo = mix(albedo, clay, dab(max(abs(-f.x - 0.0265) - 0.0024, abs(f.y - 0.1000) - 0.026), f.xy));
            }
        }
        int mark = int(P.look.y);
        if (r.y < 0.90 && r.y > 0.5) {
            float arm = abs(r.x) - 0.150;
            if (arm > 0.0 && mark > 0) {                    // rings round the upper arm
                float along = r.y + 0.35 * (abs(r.x) - 0.2);
                float d = min(abs(along - 0.772) - 0.0055, min(abs(along - 0.754) - 0.0040, abs(along - 0.738) - 0.0030));
                albedo = mix(albedo, pigment, dab(d, flat_));
            }
            if (mark == 2 && r.z > 0.02 && r.x < 0.03) albedo = mix(albedo, pigment, dab(print((r.xy - vec2(-0.056, 0.800)) * mat2(0.97, 0.26, -0.26, 0.97)), r.xy));
            if (mark == 3 && r.z > 0.02) {                  // the ribs drawn on
                float d = 1.0;
                for (int i = 0; i < 4; ++i) d = min(d, bar(vec2(abs(r.x), r.y), vec2(0.022, 0.752 - 0.026 * float(i)), vec2(0.088, 0.728 - 0.025 * float(i)), 0.0036));
                albedo = mix(albedo, clay * 0.9, dab(d, r.xy) * 0.9);
            }
        }
    } else if (vStuff == EYE) {
        vec2 e = vec2(abs(r.x) - 0.029, r.y - CHIN.y - 0.1000);
        float d = length(e), ring = noise(vec2(atan(e.y, e.x) * 9.0, d * 900.0));
        vec3 iris = P.dye[EYE].rgb * (0.6 + 0.9 * ring) * (1.0 - 0.6 * smoothstep(0.0036, 0.0054, d));
        albedo = mix(vec3(0.50, 0.44, 0.38), iris, 1.0 - smoothstep(0.0050, 0.0057, d));
        albedo = mix(albedo, vec3(0.006), 1.0 - smoothstep(0.0021, 0.0026, d));
        albedo *= 0.62 + 0.38 * smoothstep(0.0055, 0.0005, e.y);         // the lid's shadow
        open = 0.75, gloss = 1.6, power = 160.0, rough = 0.0, rim = 0.0;
    } else if (vStuff == HAIR || vStuff == FUR) {
        float streak = noise(vec2(dot(r, vec3(90.0, 40.0, 70.0)), r.y * 60.0));
        albedo *= (0.80 + 0.40 * streak) * mix(0.42, 1.08, smoothstep(0.1, 0.9, open));
        if (vStuff == FUR && r.y < 0.84 && r.z < -0.045 && r.y > 0.27) {    // the tribe's sign across the back of the cape
            float wave = r.y + 0.012 * sin(r.x * 55.0), bands = min(abs(wave - 0.43) - 0.026, min(abs(wave - 0.365) - 0.010, abs(wave - 0.495) - 0.010));
            float sign_ = min(bands, print((r.xy - vec2(0.0, 0.625)) / 2.1) * 2.1);
            albedo = mix(albedo, P.dye[PIGMENT].rgb * (0.35 + 0.65 * streak) * mix(0.5, 1.0, open), (1.0 - smoothstep(-0.004, 0.004, sign_ + (streak - 0.5) * 0.012)) * 0.85);
        }
        gloss = vStuff == HAIR ? 0.22 : 0.07, power = 12.0, rim = 0.75;
        n = normalize(n + F.right.xyz * (streak - 0.5) * 0.3 * close);
    } else if (vStuff == PELT || vStuff == SHAG) {      // the coat of a beast, combed back and down
        vec2 comb = vec2(dot(r, vec3(0.6, 0.86, -0.50)), dot(r, vec3(0.0, -0.50, -0.86)));
        float streak = noise(comb * vec2(150.0, 26.0)), clump = noise(comb * vec2(48.0, 11.0) + 7.0);
        albedo *= (0.70 + 0.32 * streak + 0.30 * clump) * mix(mix(0.74, 0.45, close), 1.04, smoothstep(0.1, 0.9, open));
        gloss = 0.10, power = 12.0, rim = mix(0.18, 0.70, close);       // from afar every lock would be a white dot
        n = normalize(n + (F.right.xyz * (streak - 0.5) * 0.35 + F.up.xyz * (clump - 0.5) * 0.30) * max(close, 0.35));
    } else if (vStuff == WET) {
        gloss = 0.9, power = 60.0, rough = 0.2, rim = 0.2;
    } else if (vStuff == HIDE || vStuff == PIGMENT) {
        vec3 weave = noised(flat_ * 95.0), crease = noised(flat_ * 32.0 + 11.0);
        n = normalize(n + (F.right.xyz * (weave.y * 0.10 + crease.y * 0.10) + F.up.xyz * (weave.z * 0.10 + crease.z * 0.10)) * max(close, 0.3));
        albedo *= (0.82 + 0.30 * weave.x + 0.10 * crease.x) * mix(0.50, 1.0, smoothstep(0.1, 0.9, open));
        albedo = mix(albedo, albedo * 0.5 + vec3(0.02, 0.012, 0.006), smoothstep(0.6, 0.85, fbm(flat_ * 14.0 + 31.0)) * 0.6);
        gloss = 0.07, power = 14.0;
        if (vStuff == PIGMENT) albedo *= 0.86 + 0.3 * smoothstep(0.35, 0.65, noise(flat_ * vec2(60.0, 240.0)));
    } else if (vStuff == BONE) {
        albedo *= 0.72 + 0.4 * noise(flat_ * vec2(120.0, 420.0));
        gloss = 0.35, power = 34.0;
    }
    vec3 matter = pow(max(albedo, vec3(0.0)), vec3(1.40)) * P.look.w * mix(1.45, 1.0, close);      // small figures are lifted out of the dark ground
    if (vStuff != EYE && vStuff != SKIN) matter = settleSnow(matter, n.y, r.xz * 6.0 + r.y, 0.55);

    // Light. Flesh lets some of it through, so its shadows are warm and their edges red.
    vec3 sunDir = F.sunDir.xyz, sun = F.sunColor.rgb;
    float ndl = dot(n, sunDir), shade_ = shadow(vWorld + n * mix(0.02, 0.010, close)) * (1.0 - 0.72 * clouds(vWorld) * (0.35 + 0.65 * (1.0 - night)));
    float lit = smoothstep(-0.02, 0.85, ndl) * shade_ * mix(0.42, 1.0, smoothstep(0.0, 0.7, open));
    vec3 sky = skyAndEarth(n) * mix(0.16, 1.0, open) * (1.0 + (1.0 - close) * (0.25 + 1.1 * night));
    vec3 half_ = normalize(sunDir + view);
    float facing = clamp(dot(n, view), 0.0, 1.0), edge = pow(1.0 - facing, 3.2);
    vec3 lamps = firelight(vWorld, n) * mix(0.25, 1.0, open);
    vec3 c = matter * (sky + sun * lit * 1.42 + lamps * 1.05);
    float seam = smoothstep(-0.28, 0.06, ndl) * (1.0 - smoothstep(0.06, 0.42, ndl));
    float even = mix(0.55, shade_, smoothstep(0.05, 0.40, ndl));     // at the edge of light the shadow map only knows stripes
    c += matter * vec3(0.95, 0.24, 0.12) * seam * sun * even * 0.15 * soft;
    float shine = pow(max(dot(n, half_), 0.0), power) * gloss * open;
    c += (sun * shade_ * step(0.0, ndl) + lamps * 0.35) * shine * (vStuff == HAIR || vStuff == FUR ? matter * 6.0 + 0.04 : vec3(0.55));
    c += (sun * (0.08 + 0.30 * even) + F.ambient.rgb * 0.30 + lamps * 0.25) * edge * rim * mix(1.8, 1.0, close) * open * (0.10 + matter * 1.6);
    if (vStuff == EYE) c += vec3(0.55, 0.60, 0.62) * smoothstep(0.0017, 0.0008, length(vec2(r.x - (r.x > 0.0 ? 0.029 : -0.029) + 0.0022, r.y - CHIN.y - 0.1024))) * (0.35 + 0.65 * (1.0 - night));

    oColor = vec4(fogOfWar(c, vec3(P.origin.x, vWorld.y, P.origin.z), 1.0) * smoothstep(0.1, 0.65, knowledge(P.origin.xyz)), nearness(vWorld));
}
