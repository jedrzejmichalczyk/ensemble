// The sky over a tableau. Fragment shaders only. Mirrors SkyUniforms in src/game/frame.h.
layout(std140, set = 3, binding = 1) uniform Sky {
    vec4 zenith, middle;
    vec4 horizon;       // w = how high the middle colour stands
    vec4 sun;           // w = cosine of its radius
    vec4 glow;          // w = how narrow
    vec4 cloud;         // w = how much of the sky they take
    vec4 night;         // x stars, y northern lights, z streaks in the clouds, w drift over the ground
    vec4 land;          // x snow line, y forest, z snow on the plain, w autumn
    vec4 grass;         // w = wet ground
} S;

// Stars sit in cells of the sky. Few are bright, and those have a colour of their own.
vec3 stars(vec3 d) {
    vec2 at = vec2(atan(d.x, d.z) * 42.0, asin(clamp(d.y, -1.0, 1.0)) * 46.0);
    vec3 sum = vec3(0.0);
    for (int k = 0; k < 2; ++k) {
        vec2 id = floor(at), q = fract(at) - 0.5 - (hash2(id + 3.0) - 0.5) * 0.7;
        float size = hash(id + 19.0), twinkle = 0.75 + 0.25 * sin(F.sunDir.w * (2.0 + 5.0 * hash(id + 7.0)) + size * 40.0);
        float big = pow(size, 9.0);
        vec3 tone = mix(vec3(0.70, 0.82, 1.0), vec3(1.0, 0.80, 0.60), hash(id + 27.0));
        sum += tone * twinkle * (0.12 + 2.4 * big) * smoothstep(0.050 + 0.060 * big, 0.0, length(q)) * step(0.35, size);
        at = at * 1.73 + 11.3;
    }
    // the great river of them
    float across = dot(d, normalize(vec3(0.62, 0.42, -0.30))), along = atan(d.y, d.x + d.z);
    vec2 w = vec2(along * 3.2, across * 6.0);
    float band = exp(-across * across * 26.0), dust = fbm(w * 2.3 + 4.0), dark = smoothstep(0.42, 0.70, fbm(w * vec2(2.2, 3.4) + 21.0)) * exp(-across * across * 120.0);
    sum += band * (0.35 + 1.1 * dust * dust) * (1.0 - 0.85 * dark) * mix(vec3(0.10, 0.12, 0.17), vec3(0.17, 0.12, 0.11), smoothstep(0.35, 0.7, dust)) * 0.9;
    return sum;
}

// Northern lights: folded curtains, each hanging from a wandering line, rayed by the field they follow.
vec3 aurora(vec3 d) {
    float t = F.sunDir.w * 0.05, up = d.y;
    float az = dot(d, F.right.xyz) * 2.2;
    vec3 sum = vec3(0.0);
    for (int k = 0; k < 3; ++k) {
        float f = float(k);
        float fold = noise(vec2(az * (1.2 + 0.5 * f) + t * (1.0 + f) + f * 7.0, t * 0.7 + f * 3.0)) - 0.5;
        float foot = 0.17 + 0.075 * f + fold * 0.20 + 0.05 * az * (f - 1.0);
        float over = (up - foot) / (0.16 + 0.06 * f);
        float rays = noise(vec2((az + fold * 0.7) * (34.0 - 7.0 * f) + f * 11.0, t * 9.0 + over * 0.25)) * 0.65 + noise(vec2((az + fold) * 90.0, t * 14.0)) * 0.35;
        float hang = smoothstep(-0.05, 0.05, over) * exp(-max(over, 0.0) * (1.5 + 1.4 * rays));
        float where = smoothstep(0.30, 0.66, noise(vec2(az * 1.1 - t * 1.3 + f * 5.0, f * 9.0 + t)));
        vec3 tone = mix(vec3(0.10, 0.80, 0.42), vec3(0.38, 0.16, 0.62), smoothstep(0.25, 1.5, over));
        tone = mix(tone, vec3(0.75, 0.25, 0.40), smoothstep(0.04, -0.04, over) * 0.5);
        sum += tone * hang * where * (0.35 + 0.95 * rays) * (0.75 - 0.17 * f);
    }
    return sum;
}

// `d` points away from the eye. sharp: with the disc of the sun and the stars; water does without.
vec3 sky(vec3 d, bool sharp) {
    float up = max(d.y, 0.0), towards = dot(d, S.sun.xyz);
    vec3 c = mix(S.horizon.rgb, S.middle.rgb, smoothstep(0.0, S.horizon.w, up));
    c = mix(c, S.zenith.rgb, smoothstep(S.horizon.w * 0.6, 0.75, up));
    float near = max(towards, 0.0);
    // the glow hugs the horizon: low light has come a long way through the dust
    float flat_ = max(1.0 - up * 2.2, 0.0);
    c += S.glow.rgb * (0.16 * pow(near, max(S.glow.w * 0.12, 1.0)) * flat_ + 0.42 * pow(near, S.glow.w) + 0.9 * pow(near, S.glow.w * 14.0));
    if (sharp && S.night.x > 0.0) c += stars(d) * S.night.x * smoothstep(0.02, 0.22, up);
    if (S.night.y > 0.0) c += aurora(d) * S.night.y;

    if (S.cloud.w > 0.0) {
        // long banks seen nearly from the side: thin near the horizon, torn above
        vec2 q = vec2(dot(d, F.right.xyz), 1.0) / (up + 0.10);
        q.x += F.sunDir.w * 0.004;
        vec2 warp = vec2(fbm(q * vec2(0.55, 0.9)), fbm(q * vec2(0.55, 0.9) + 5.0)) - 0.5;
        vec2 at = q * vec2(1.05, mix(0.55, 1.15, S.night.z)) + warp * vec2(1.5, 0.9);
        float body = fbm(at * 1.25 + 3.0) * 0.72 + fbm(at * 4.6 + 9.0) * 0.28;
        float need = 0.78 - S.cloud.w * 0.45, some = smoothstep(need, need + 0.17, body) * smoothstep(0.0, 0.05, up) * smoothstep(0.95, 0.35, up);
        float thin = 1.0 - smoothstep(need + 0.02, need + 0.24, body);          // edges let the light through
        float lower = fbm(at * 1.25 + vec2(3.0, 3.0 + 0.16)) - fbm(at * 1.25 + 3.0);
        vec3 shade_ = mix(S.middle.rgb, S.zenith.rgb, 0.45) * 0.72;
        vec3 lit = S.cloud.rgb * (0.30 + 0.9 * pow(near, 3.0) + 1.5 * thin * pow(near, 10.0));
        c = mix(c, mix(shade_, lit, clamp(0.28 + thin * 0.65 + lower * 2.2, 0.0, 1.0)), some * 0.92);
    }
    if (sharp && S.sun.w < 1.0) {
        float edge = (1.0 - S.sun.w) * 0.035;
        float disc = smoothstep(S.sun.w - edge, S.sun.w + edge, towards);
        vec3 face = S.glow.rgb * 6.0 + vec3(1.6, 1.1, 0.5);
        if (dot(S.sun.xyz, F.sunDir.xyz) < 0.98) {      // then it is the moon, and it has a face
            vec2 q = vec2(dot(d - S.sun.xyz, F.right.xyz), dot(d - S.sun.xyz, F.up.xyz)) / sqrt(max(2.0 - 2.0 * S.sun.w, 1e-6));
            float seas = smoothstep(0.42, 0.62, fbm(q * 1.7 + 4.2)) * 0.34 + 0.12 * fbm(q * 6.0);
            face = S.cloud.rgb * (1.35 - seas) * (1.0 - 0.25 * dot(q, q));
        }
        c = mix(c, face, disc);
    }
    return c;
}
