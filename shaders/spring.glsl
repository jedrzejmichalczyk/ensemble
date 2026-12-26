// The water of the spring where tribes meet, on its own mesh (landmarks.cpp). Falling it is drawn out into white threads; in the pool rings run
// outwards from where it strikes. In winter both stand still. Needs common.glsl and matter.glsl.
Stuff waterOf(vec3 q, vec4 grain, vec3 n) {
    Stuff s = Stuff(vec3(0.0), 0.0, 0.10, 20.0, 0.0, 1.0, 0.0, 1.0);
    float t = F.sunDir.w, ice = smoothstep(0.35, 0.8, F.ambient.w), steep = smoothstep(0.86, 0.55, n.y);
    vec2 f = vec2(grain.x, grain.y * 5.0);
    float bend = (noise(vec2(f.y * 1.3, 3.0)) - 0.5) * 0.10;
    float run = noise(vec2((f.x + bend) * 11.0, f.y * 1.1 - t * 2.3)) * 0.55 + noise(vec2((f.x - bend) * 27.0, f.y * 2.2 - t * 4.1)) * 0.45;
    float stood = noise(vec2(f.x * 13.0, f.y * 0.35 + 5.0)) * 0.6 + noise(vec2(f.x * 31.0, f.y * 0.8)) * 0.4;
    float white = smoothstep(0.30, 0.66, mix(run, stood, ice)) * (0.55 + 0.45 * smoothstep(0.15, 0.5, grain.y));
    float hem = min(grain.x, 1.0 - grain.x) - 0.10 * noise(vec2(f.y * 3.0 - t * 2.6 * (1.0 - ice), grain.x < 0.5 ? 1.0 : 7.0)) * (1.0 - ice);
    vec3 falling = mix(vec3(0.16, 0.24, 0.25), vec3(0.80, 0.88, 0.90), white);
    float a = grain.y * 6.2832, far = grain.x, wave = sin(far * 46.0 - t * 5.2 + noise(vec2(cos(a), sin(a)) * 2.0 + t * 0.3) * 4.0);
    float churn = smoothstep(0.50, 0.05, far + (noise(q.xz * 9.0 + vec2(t * 0.9, -t * 0.7)) - 0.5) * 0.45);
    vec3 still = mix(vec3(0.030, 0.075, 0.078), vec3(0.075, 0.125, 0.095), smoothstep(0.55, 1.0, far));
    still = mix(still, vec3(0.62, 0.72, 0.74), churn * 0.75 * (1.0 - ice));
    s.albedo = mix(still, falling, steep);
    s.albedo = mix(s.albedo, vec3(0.44, 0.56, 0.62) * (0.70 + 0.5 * noise3(q * 6.0)) + 0.16 * white * steep, ice * 0.92);
    s.height = mix(wave * 0.0035 * (1.0 - far * 0.6) + churn * 0.02 * noise(q.xz * 21.0 + t * 2.0), white * 0.022, steep) * mix(1.0, 0.6, ice);
    s.cover = mix(1.0, clamp(hem / max(fwidth(hem), 1e-4) + 0.5, 0.0, 1.0), steep);
    s.gloss = 0.9, s.power = 60.0, s.through = 0.12 * steep;
    s.leaf = max(max(white * steep, churn), ice);        // where nothing is mirrored in it
    return s;
}
