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
layout(location = 5) in vec4 vAlong;
layout(location = 6) in vec3 vStrand;
layout(std140, set = 3, binding = 1) uniform Person {
    vec4 dye[8];        // by stuff: skin, hair, fur, hide, bone, eye, pigment, plain
    vec4 look;          // x face paint, y body paint and, as its fraction, how badly they are hurt, z grime, w brightness
    vec4 origin;        // w = seed
    vec4 params;        // y opacity, z old, w in a coat of fur
    vec4 face;          // xy where the eyes look, z how flushed the skin is, w how far the lids are closed
} P;
layout(location = 0) out vec4 oColor;

const int SKIN = 0, HAIR = 1, FUR = 2, HIDE = 3, BONE = 4, EYE = 5, PIGMENT = 6, PELT = 8, SHAG = 9, WET = 10;
const vec3 CHIN = vec3(0.0, 0.932, 0.022);
const vec2 EYE_AT = vec2(0.0305, 0.0990);     // from the chin: see Rest in skeleton.cpp

// A lock is a flat ribbon of clay. Here it falls apart into its hairs: lighter and darker ones, and towards the tip gaps between them.
// Returns how light the hair is here; cover becomes less than one where there is none.
float hairs(float across, float t, float which, float many, float fray, inout float cover) {
    float x = across * many * 0.5 + which * 91.0, fine = 1.0 - smoothstep(0.35, 1.1, fwidth(x));      // where one hair is thinner than a pixel only their mean is left
    float a = noise(vec2(x, t * 2.2 + which * 17.0)), b = noise(vec2(x * 2.7 + 5.0, t * 3.1));
    float gap = noise(vec2(x * 1.15 + 31.0, t * 0.7 + which * 5.0));
    cover = mix(1.0, smoothstep(-0.10, 0.10, gap - smoothstep(1.0 - fray, 1.12, t + 0.22 * abs(across)) * 0.85 - smoothstep(0.10, 0.0, t) * 0.45), fine);
    return mix(1.0, 0.36 + 0.80 * smoothstep(0.12, 0.88, a) + 0.48 * b, fine);
}
// Light on hair gleams along lines across it: once white and sharp from the surface, once wide and coloured from within.
vec3 sheen(vec3 along, vec3 n, vec3 l, vec3 view, vec3 tone, float sharp) {
    vec3 h = normalize(l + view);
    float up = dot(normalize(along + n * 0.10), h), down = dot(normalize(along - n * 0.16), h), faces = smoothstep(-0.25, 0.35, dot(n, l));
    return (vec3(mix(0.035, 0.13, smoothstep(120.0, 420.0, F.right.w))) * pow(max(1.0 - up * up, 0.0), sharp) + tone * mix(0.55, 1.6, smoothstep(120.0, 420.0, F.right.w)) * pow(max(1.0 - down * down, 0.0), sharp * 0.18)) * faces;
}

// A stroke of pigment laid on with fingers: solid in the middle, broken where the skin is rough.
float dab(float d, vec2 at) {
    float ragged = (noise(at * 260.0) - 0.5) * 0.0030 + (noise(at * 900.0) - 0.5) * 0.0014;
    return (1.0 - smoothstep(-0.0006, 0.0010, d + ragged)) * (0.80 + 0.20 * smoothstep(0.30, 0.62, fbm(mat2(0.80, 0.60, -0.60, 0.80) * at * 190.0 + 7.0)));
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

    vec3 n = upright(vNormal), view = normalize(cross(F.right.xyz, F.up.xyz)), r = vRest;
    float close = smoothstep(120.0, 420.0, F.right.w);       // fine detail only where there are pixels for it
    vec4 dyed = clamp(vColor, 0.0, 1.0);      // the middle of a pixel may lie beside a sliver of fur, and what is guessed there can be anything
    float open = dyed.a, night = F.sunColor.w;
    vec3 albedo = dyed.rgb * P.dye[vStuff == PELT || vStuff == SHAG ? FUR : clamp(vStuff, 0, 7)].rgb;
    vec2 flat_ = abs(n.y) > 0.75 ? r.xz : r.xy + vec2(r.z * 0.8, r.z * 0.3);
    float rough = 0.6, gloss = 0.06, power = 18.0, soft = 0.0, rim = 0.35, silk = 0.0, cover = 1.0;
    vec3 along = dot(vAlong.xyz, vAlong.xyz) > 0.2 ? normalize(vAlong.xyz) : vec3(0.0);
    bool lock = vStrand.y > 0.0, combed = along != vec3(0.0);

    float drawn = fwidth(dot(vWorld, F.up.xyz)) / max(fwidth(r.y), 1e-6);        // how far the skin is stretched here, from top to bottom
    if (vStuff == SKIN) {
        vec3 f = r - CHIN;
        vec2 face = vec2(abs(f.x), f.y);
        bool onFace = f.y > -0.03 && f.z > -0.035, front = f.z > 0.0;
        // blood under the skin, dust on top of it
        float blotch = fbm(flat_ * 26.0 + P.origin.w * 9.0);
        albedo *= 0.94 + 0.12 * blotch;
        albedo = mix(albedo, albedo * vec3(1.10, 0.86, 0.80), smoothstep(0.55, 0.8, noise(flat_ * 40.0 + 3.0)) * 0.22);
        float warmth = 0.0;
        if (onFace) warmth = 0.55 * smoothstep(0.030, 0.006, length(vec2(face.x - 0.040, (f.y - 0.066) * 1.2))) * step(0.0, f.z) + 0.75 * smoothstep(0.016, 0.004, length(vec3(f.x, f.y - 0.070, f.z - 0.082) * vec3(1.0, 0.8, 1.0))) + 0.6 * smoothstep(0.064, 0.072, face.x);
        else warmth = 0.6 * smoothstep(0.055, 0.020, length(vec2(abs(r.x) - 0.226, (r.y - 0.686) * 0.9))) * smoothstep(0.01, -0.03, r.z) + 0.55 * smoothstep(0.52, 0.47, r.y) * smoothstep(0.19, 0.23, abs(r.x));
        albedo = mix(albedo, albedo * vec3(1.32, 0.80, 0.68), clamp(warmth + P.face.z * 0.35 * float(onFace), 0.0, 1.0) * 0.55);
        if (onFace) albedo = mix(albedo, albedo * vec3(0.86, 0.90, 0.98), smoothstep(0.052, 0.030, f.y) * step(-0.02, f.z) * 0.35);       // cooler round the jaw
        float dirt = smoothstep(0.42, 0.80, fbm(flat_ * 17.0 + 20.0 + P.origin.w * 5.0)) * P.look.z + smoothstep(0.75, 0.15, open) * 0.35 * P.look.z;
        albedo = mix(albedo, vec3(0.115, 0.080, 0.055), clamp(dirt, 0.0, 0.8) * 0.62);
        float lips = 0.0;
        if (onFace && front && f.z > 0.035) {
            float across = face.x / (P.params.z < 0.0 ? 0.78 : 1.0);          // a child has a smaller mouth: kSmallMouth in figure.cpp
            float u = min(across / 0.0272, 1.0), arch = sqrt(max(1.0 - u * u, 0.0)), between = 0.0404 + 0.0013 * u * u;
            float top = between + 0.0080 * pow(arch, 1.25) - 0.0017 * smoothstep(0.0055, 0.0, across), bottom = between - 0.0096 * arch;
            open = mix(open, max(open, 0.86), smoothstep(0.034, 0.016, length((f.xy - vec2(0.0, 0.041)) * vec2(0.80, 1.35))));       // lips are no cave
            lips = smoothstep(-0.0005, 0.0010, min(top - f.y, f.y - bottom)) * smoothstep(0.0285, 0.0255, across);
            albedo *= mix(vec3(1.0), mix(vec3(1.02, 0.68, 0.62), vec3(0.96, 0.78, 0.72), abs(P.params.z)), lips * (f.y > between ? 1.0 : 0.80));
            albedo = mix(albedo, vec3(0.085, 0.030, 0.024), smoothstep(0.0014, 0.0004, abs(f.y - between)) * smoothstep(0.0300, 0.0250, across) * 0.88);
            if (close > 0.6 && drawn > 2.7 && abs(f.y - between) < 0.0034 && across < 0.028) discard;      // between open lips: see mouth() in figure.cpp
        }
        albedo *= mix(vec3(0.60, 0.48, 0.44), vec3(1.0), smoothstep(0.05, 0.85, open));
        mat2 turn = mat2(0.80, 0.60, -0.60, 0.80);
        vec3 pores = noised(turn * flat_ * 420.0), lines = noised(turn * flat_ * 110.0 + 5.0);
        n = normalize(n + (F.right.xyz * (pores.y * 0.026 + lines.y * 0.016) + F.up.xyz * (pores.z * 0.026 + lines.z * 0.016)) * close);
        if (P.params.z > 0.0 && onFace && front && close > 0.0) {       // a life outdoors: lines across the brow, round the eyes, down the cheeks
            float wander = noise(face * 60.0) * 2.6 + noise(f.xy * 140.0) * 1.1;
            vec2 corner = face - vec2(0.045, 0.098);
            float brow = smoothstep(0.122, 0.132, f.y) * smoothstep(0.052, 0.030, face.x), foot = smoothstep(0.003, 0.008, corner.x) * smoothstep(0.024, 0.010, length(corner));
            float cheek = smoothstep(0.024, 0.032, face.x) * smoothstep(0.088, 0.070, f.y) * smoothstep(0.012, 0.030, f.y), eye = smoothstep(0.018, 0.012, abs(face.x - 0.0305)) * smoothstep(0.0890, 0.0850, f.y) * smoothstep(0.073, 0.079, f.y);
            float a = f.y * 760.0 + wander, b = atan(corner.y, corner.x) * 13.0 + wander * 0.6, d = (face.x * 0.95 + (f.y - 0.05) * 0.42) * 850.0 + wander * 1.8, e = f.y * 1500.0 - face.x * 220.0 + wander;
            float line = brow * pow(0.5 + 0.5 * sin(a), 5.0) + foot * pow(0.5 + 0.5 * sin(b), 4.0) + cheek * 0.55 * pow(0.5 + 0.5 * sin(d), 5.0) + 0.6 * eye * pow(0.5 + 0.5 * sin(e), 4.0);
            n = normalize(n + close * (F.up.xyz * (brow * cos(a) * 0.20 + foot * cos(b) * 0.22 + 0.16 * eye * cos(e)) + F.right.xyz * sign(f.x) * cheek * cos(d) * 0.15));
            albedo *= 1.0 - 0.42 * clamp(line, 0.0, 1.0) * close;
        }
        gloss = 0.21 * (0.6 + 0.8 * pores.x) + 0.30 * lips, power = 18.0 + 16.0 * lips, soft = 1.0, rim = 0.5;

        vec3 pigment = P.dye[PIGMENT].rgb * 0.72, soot = vec3(0.022, 0.018, 0.017), clay = vec3(0.60, 0.55, 0.46);
        int style = int(P.look.x);
        if (onFace && front && style > 0) {
            vec2 eye = face - EYE_AT;
            if (style == 1) {           // a band of ochre from temple to temple, soot in the sockets
                albedo = mix(albedo, pigment, dab(abs(f.y - 0.099) - 0.0155 + 0.05 * max(face.x - 0.045, 0.0), f.xy));
                albedo = mix(albedo, soot, dab(length(eye * vec2(0.72, 1.20)) - 0.0100, f.xy) * 0.85);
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
                albedo = mix(albedo, soot, dab(max(-f.x + 0.0015 + 0.004 * sin(f.y * 90.0), 0.034 - 0.64 * f.z + 0.0015 * sin(f.x * 150.0) - f.y), f.xy) * 0.94);        // down to the jaw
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
        float hurt = fract(P.look.y);
        if (hurt > 0.02) {              // claws were here: across a cheek, an upper arm, the ribs, a thigh. Dark where it has dried, raw in the middle.
            float side = P.origin.w > 0.5 ? 1.0 : -1.0, d = 1.0, deep = 0.0016 + 0.0016 * hurt;
            vec2 q = onFace ? vec2(f.x * side, f.y) : vec2(r.x * side, r.y);
            for (int i = 0; i < 3; ++i) {
                float k = float(i), wide = deep * (i == 1 ? 1.25 : 0.80);
                if (onFace && front) {
                    d = min(d, bar(q, vec2(0.018 + 0.0110 * k, 0.090 - 0.006 * k), vec2(0.029 + 0.0095 * k, 0.050 - 0.004 * k), wide * 0.75));
                    if (hurt > 0.45) d = min(d, bar(q, vec2(-0.014 - 0.0010 * k, 0.166 - 0.004 * k), vec2(-0.0225 + 0.0012 * k, 0.122 + 0.016 * k), wide * 0.70));
                } else if (!onFace) {
                    d = min(d, bar(q, vec2(0.170 + 0.012 * k, 0.790 - 0.010 * k), vec2(0.205 + 0.010 * k, 0.735 - 0.012 * k), wide * 1.4));
                    if (r.z > 0.0 && hurt > 0.35) d = min(d, bar(q, vec2(-0.095 + 0.026 * k, 0.812 - 0.004 * k), vec2(-0.030 + 0.026 * k, 0.722 - 0.006 * k), wide * 1.7));
                    if (r.z > 0.0 && hurt > 0.55) d = min(d, bar(q, vec2(0.052 + 0.014 * k, 0.400 - 0.006 * k), vec2(0.078 + 0.013 * k, 0.325 - 0.008 * k), wide * 1.7));
                }
            }
            vec2 at = onFace ? f.xy : flat_;
            float sore = smoothstep(0.011, 0.0, d), cut = dab(d, at) * (0.45 + 0.55 * smoothstep(0.12, 0.45, hurt)), run = smoothstep(0.62, 0.80, noise(vec2(at.x * 420.0, at.y * 36.0))) * smoothstep(0.020 * hurt, 0.0, d) * step(0.0, d) * smoothstep(0.25, 0.75, hurt);
            albedo = mix(albedo, albedo * vec3(1.10, 0.62, 0.56), sore * mix(0.45, 0.75, hurt));
            albedo = mix(albedo, vec3(0.150, 0.016, 0.012), max(cut, run * 0.55));
            albedo = mix(albedo, vec3(0.42, 0.045, 0.030), smoothstep(-deep * 0.35, -deep * 0.8, d) * cut * 0.8);
            gloss += 0.45 * cut * hurt;
        }
    } else if (vStuff == EYE) {
        float side = r.x > 0.0 ? 1.0 : -1.0;
        vec2 whole = vec2(abs(r.x) - EYE_AT.x, r.y - CHIN.y - EYE_AT.y), e = whole - vec2(P.face.x * side, P.face.y) * vec2(0.0052, 0.0034);
        float d = length(e), ring = noise(vec2(atan(e.y, e.x) * 9.0, d * 700.0));
        vec3 iris = P.dye[EYE].rgb * (0.55 + 0.55 * ring) * mix(1.35, 1.0, smoothstep(0.0032, 0.0066, d)) * (1.0 - 0.85 * smoothstep(0.0062, 0.0080, d)) * (1.0 + 1.1 * smoothstep(0.002, -0.006, e.y));       // lit from below, where the light falls through
        albedo = mix(mix(vec3(0.93, 0.89, 0.82), vec3(0.80, 0.60, 0.53), smoothstep(0.009, 0.017, abs(whole.x))), iris, 1.0 - smoothstep(0.0078, 0.0087, d));
        albedo = mix(albedo, vec3(0.004), 1.0 - smoothstep(0.0036, 0.0043, d));
        float lash = whole.y + whole.x * whole.x * 14.0;
        albedo *= 0.38 + 0.62 * smoothstep(0.0054, 0.0, lash - 0.0024 + 0.0150 * P.face.w);           // the lid's shadow
        float lid = mix(0.0120, -0.0062, P.face.w);
        if (P.face.w > 0.02) albedo = mix(albedo, mix(vec3(0.03), P.dye[SKIN].rgb * 0.80, smoothstep(lid, lid + 0.0016, lash)), smoothstep(lid - 0.0006, lid, lash));
        open = 0.72, gloss = 1.1, power = 180.0, rough = 0.0, rim = 0.0;
    } else if (vStuff == HAIR || vStuff == FUR) {
        float streak = noise(vec2(dot(r, vec3(90.0, 40.0, 70.0)), r.y * 60.0));
        if (lock) streak = hairs(vAlong.w, vStrand.x, vStrand.y, vStuff == HAIR ? 9.0 : 7.0, vStuff == HAIR ? 0.45 : 0.70, cover);
        else if (combed) {          // hair lying flat on what it grows from
            streak = 0.80 * noise(vec2(dot(r, vec3(310.0, 90.0, 260.0)), dot(r, vec3(20.0, 60.0, 30.0)))) + 0.38 * noise(vec2(dot(r, vec3(-240.0, 50.0, 330.0)), r.y * 40.0)) + 0.5;
            if (vStrand.z > 0.0) cover = 1.0 - smoothstep(-0.22, 0.22, vStrand.z * 1.5 - 0.25 - 0.55 * noise(vec2(dot(r, vec3(420.0, 160.0, 380.0)), dot(r, vec3(-90.0, 130.0, 60.0)))) - 0.45 * noise(r.xy * 900.0));
            float shorn = vStuff == HAIR && combed && !lock ? smoothstep(0.25, 0.55, vStrand.z) * smoothstep(0.97, 0.80, vStrand.z) : 0.0;
        if (shorn > 0.0) {          // what a flint razor leaves: the skin, and the shadow of the hair in it
            float grain = noise(vec2(dot(r, vec3(520.0, 90.0, 610.0)), r.y * 700.0));
            albedo = mix(albedo, mix(P.dye[SKIN].rgb * vec3(0.62, 0.60, 0.62), P.dye[HAIR].rgb * 0.45, 0.38 + 0.34 * grain), shorn);
            cover = max(cover, shorn), silk *= 1.0 - shorn, gloss *= 1.0 - 0.7 * shorn;
        }
    } else streak += 0.4;
        streak = clamp(streak, 0.0, 1.8);
        albedo *= mix(1.0, streak, 0.85) * mix(0.40, 1.06, smoothstep(0.1, 0.9, open));
        if (vStuff == FUR && r.y < 0.84 && r.z < -0.045 && r.y > 0.27) {    // the tribe's sign across the back of the cape, or of the coat
            float wave = r.y + 0.012 * sin(r.x * 55.0), bands = min(abs(wave - 0.43) - 0.026, min(abs(wave - 0.365) - 0.010, abs(wave - 0.495) - 0.010));
            float sign_ = min(bands, print((r.xy - vec2(0.0, 0.625)) / 2.1) * 2.1);
            albedo = mix(albedo, P.dye[PIGMENT].rgb * (0.25 + 0.60 * streak) * mix(0.5, 1.0, open), (1.0 - smoothstep(-0.004, 0.004, sign_ + (streak - 1.0) * 0.012)) * 0.85);
        }
        gloss = 0.0, rim = vStuff == HAIR ? 0.45 : 0.75, silk = (vStuff == HAIR ? 1.0 : 0.45) * (lock ? 1.0 : 0.30);
        if (!combed) gloss = 0.12, power = 12.0;
        n = normalize(n + (lock ? cross(along, n) : F.right.xyz) * (streak - 1.0) * 0.45 * close);
    } else if (vStuff == PELT || vStuff == SHAG) {      // the coat of a beast, combed back and down
        vec2 comb = vec2(dot(r, vec3(0.6, 0.86, -0.50)), dot(r, vec3(0.0, -0.50, -0.86)));
        float streak = noise(comb * vec2(150.0, 26.0)), clump = noise(comb * vec2(48.0, 11.0) + 7.0);
        albedo *= (0.70 + 0.32 * streak + 0.30 * clump) * mix(mix(0.74, 0.45, close), 1.04, smoothstep(0.1, 0.9, open));
        gloss = 0.10, power = 12.0, rim = mix(0.18, 0.70, close);       // from afar every lock would be a white dot
        n = normalize(n + (F.right.xyz * (streak - 0.5) * 0.35 + F.up.xyz * (clump - 0.5) * 0.30) * max(close, 0.35));
    } else if (vStuff == WET) {
        gloss = 0.9, power = 60.0, rough = 0.2, rim = 0.2;
    } else if (vStuff == HIDE || vStuff == PIGMENT) {
        // hide falls in long folds, wears thin and dark where hands and straps rub it, and shows how it was scraped
        mat2 slant = mat2(0.91, 0.41, -0.41, 0.91);
        vec3 weave = noised(slant * flat_ * 95.0), crease = noised(slant * flat_ * vec2(46.0, 13.0) + 11.0), scrape = noised(transpose(slant) * flat_ * vec2(60.0, 340.0));
        n = normalize(n + (F.right.xyz * (weave.y * 0.05 + crease.y * 0.13) + F.up.xyz * (weave.z * 0.05 + crease.z * 0.05 + scrape.z * 0.03)) * max(close, 0.3));
        albedo *= (0.74 + 0.20 * weave.x + 0.16 * crease.x + 0.12 * scrape.x) * mix(0.50, 1.0, smoothstep(0.1, 0.9, open));
        albedo = mix(albedo, albedo * vec3(0.84, 0.68, 0.50), smoothstep(0.35, 0.75, fbm(slant * flat_ * 9.0 + 3.0)) * 0.55);
        albedo = mix(albedo, albedo * 0.5 + vec3(0.02, 0.012, 0.006), smoothstep(0.6, 0.85, fbm(flat_ * 14.0 + 31.0)) * 0.6);
        gloss = 0.07, power = 14.0;
        float hurt = fract(P.look.y);
        if (hurt > 0.15) albedo = mix(albedo, vec3(0.155, 0.022, 0.015), 0.85 * smoothstep(0.0, 0.10, hurt * 0.34 - 0.16 * noise(flat_ * 40.0) - 1.6 * length((r - vec3(P.origin.w > 0.5 ? -0.045 : 0.045, 0.66, 0.09)) * vec3(1.0, 0.55, 0.6))));     // what has soaked into the hide
        if (vStuff == PIGMENT) albedo *= 0.86 + 0.3 * smoothstep(0.35, 0.65, noise(flat_ * vec2(60.0, 240.0)));
    } else if (vStuff == BONE) {
        albedo *= 0.72 + 0.4 * noise(flat_ * vec2(120.0, 420.0));
        gloss = 0.35, power = 34.0;
    }
    if (vStuff < PELT) albedo *= mix(0.80, 1.10, smoothstep(0.05, 1.00, r.y));        // painted lightest where one looks first: the face
    vec3 matter = pow(max(albedo, vec3(0.0)), vec3(1.40)) * P.look.w * mix(vStuff == HAIR ? 0.95 : 1.45, 1.0, close);      // small figures are lifted out of the dark ground, but dark hair stays dark
    if (vStuff == HAIR) matter *= mix(1.0, 1.0 / (1.0 + 5.0 * max(matter.g - 0.06, 0.0)), close);       // or white hair is one white patch
    if (vStuff == SKIN) matter *= mix(vec3(0.74, 0.72, 0.74), vec3(0.66, 0.65, 0.68), close);        // these were dark people, and the light of a portrait is bright
    if (vStuff != EYE && vStuff != SKIN) matter = mix(matter, settleSnow(matter, n.y, r.xz * 6.0 + r.y, 0.55), smoothstep(0.075, 0.105, length(r - CHIN - vec3(0.0, 0.085, 0.045))));       // none in the hood

    // Light. Flesh lets some of it through, so its shadows are warm and their edges red.
    vec3 sunDir = F.sunDir.xyz, sun = F.sunColor.rgb;
    float ndl = dot(n, sunDir), shade_ = shadow(vWorld + n * mix(0.02, 0.010, close)) * (1.0 - 0.72 * clouds(vWorld) * (0.35 + 0.65 * (1.0 - night)));
    float lit = smoothstep(-0.02, 0.85, ndl) * shade_ * mix(0.42, 1.0, smoothstep(0.0, 0.7, open));
    vec3 sky = skyAndEarth(n) * mix(0.16, 1.0, open) * (1.0 + (1.0 - close) * (0.25 + 1.1 * night));
    vec3 half_ = normalize(sunDir + view);
    float facing = clamp(dot(n, view), 0.0, 1.0), edge = pow(1.0 - facing, 3.2);
    vec3 lamps = firelight(vWorld, n) * mix(0.25, 1.0, open);
    vec3 c = matter * (sky + sun * lit * 1.42 + lamps * 1.05);
    if (silk > 0.0 && combed) {
        c += sheen(along, n, sunDir, view, matter, 70.0) * sun * shade_ * silk * open;
        c += sheen(along, n, normalize(view + F.up.xyz * 0.9), view, matter, 40.0) * F.ambient.rgb * 0.55 * silk * open;       // the sky
        for (int i = 0; i < int(F.screen.w); ++i) {
            vec3 d = F.lightPos[i].xyz - vWorld;
            float k = clamp(1.0 - length(d) / F.lightPos[i].w, 0.0, 1.0);
            if (k > 0.0) c += sheen(along, n, normalize(d), view, matter, 50.0) * F.lightCol[i].rgb * k * k * 0.45 * silk * open;
        }
    }
    // Whoever one has to find at a glance brings a little light of their own: a lamp over the shoulder of whoever looks, and one behind that draws the edge.
    float small = 1.0 - close, over = max(dot(n, normalize(view * 0.55 + F.up.xyz * 0.80 - F.right.xyz * 0.55)), 0.0);
    vec3 there = mix(matter, pow(matter, vec3(0.70)), small * night);        // black fur in the black of night
    c += there * max(F.ambient.rgb * 1.15 + sun * 0.20, vec3(0.80, 0.84, 1.00) * night * max(small, 0.75)) * over * over * mix(0.35, 1.05 + 0.85 * (1.0 - lit), small) * mix(0.35, 1.0, open);       // most of all in the shade
    float back = smoothstep(-0.05, 0.75, dot(n, normalize(F.up.xyz * 0.75 + F.right.xyz * 0.70 - view * 0.30))) * pow(1.0 - facing, mix(3.0, 1.7, small));
    c += (F.ambient.rgb * 1.2 + sun * 0.38 + lamps * 0.3) * back * (0.05 + matter * 1.9) * mix(0.45, 1.25, small) * open * (vStuff == EYE ? 0.0 : 1.0);
    float seam = smoothstep(-0.28, 0.06, ndl) * (1.0 - smoothstep(0.06, 0.42, ndl));
    float even = mix(0.55, shade_, smoothstep(0.05, 0.40, ndl));     // at the edge of light the shadow map only knows stripes
    c += matter * vec3(0.95, 0.24, 0.12) * seam * sun * even * 0.15 * soft;
    float shine = pow(max(dot(n, half_), 0.0), power) * gloss * open;
    c += (sun * shade_ * step(0.0, ndl) + lamps * 0.35) * shine * (vStuff == HAIR || vStuff == FUR ? matter * 6.0 + 0.04 : vec3(0.55));
    c += (sun * (0.08 + 0.30 * even) + F.ambient.rgb * 0.30 + lamps * 0.25) * edge * rim * mix(1.8, 1.0, close) * open * (0.10 + matter * 1.6);
    if (vStuff == EYE) c += vec3(0.85, 0.90, 0.92) * (1.0 - P.face.w) * (smoothstep(0.0026, 0.0015, length(vec2(r.x - (r.x > 0.0 ? EYE_AT.x : -EYE_AT.x) + 0.0030, r.y - CHIN.y - EYE_AT.y - 0.0034))) + 0.25 * smoothstep(0.0018, 0.0009, length(vec2(r.x - (r.x > 0.0 ? EYE_AT.x : -EYE_AT.x) - 0.0030, r.y - CHIN.y - EYE_AT.y + 0.0036)))) * (0.45 + 0.55 * (1.0 - night));

    thin(P.params.y * cover);
    oColor = vec4(fogOfWar(c, vec3(P.origin.x, vWorld.y, P.origin.z), 1.0) * smoothstep(0.1, 0.65, knowledge(P.origin.xyz)), nearness(vWorld));
}
