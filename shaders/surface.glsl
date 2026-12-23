// Lighting, fog of war and the cave wall. Fragment shaders of the world pass only.
layout(set = 2, binding = 0) uniform sampler2DShadow shadowMap;
layout(set = 2, binding = 1) uniform sampler2D sightMap;    // r visible, g explored; one texel per tile
layout(set = 2, binding = 2) uniform sampler2D glyphMap;    // 8x8 cave paintings

float shadow(vec3 p) {
    vec4 c = F.shadowProj * vec4(p, 1.0);
    vec2 uv = c.xy * vec2(0.5, -0.5) + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1.0;
    float s = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) s += texture(shadowMap, vec3(uv + vec2(x, y) * 1.2 / 2048.0, c.z - 0.0015));
    return s / 9.0;
}

vec3 pointLights(vec3 p, vec3 n) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(F.screen.w); ++i) {
        vec3 d = F.lightPos[i].xyz - p;
        float k = clamp(1.0 - length(d) / F.lightPos[i].w, 0.0, 1.0);
        sum += F.lightCol[i].rgb * k * k * (0.45 + 0.55 * max(dot(n, normalize(d)), 0.0));
    }
    return sum;
}

vec3 caveWall(vec2 p) {
    return mix(vec3(0.40, 0.29, 0.20), vec3(0.66, 0.51, 0.35), fbm(p * 0.4));
}

// What the player does not know yet is still bare rock.
vec3 fogOfWar(vec3 color, vec3 world) {
    vec2 s = texture(sightMap, world.xz / F.screen.z).rg;
    float grey = dot(color, vec3(0.3, 0.6, 0.1));
    color = mix(mix(vec3(grey) * vec3(0.72, 0.62, 0.50), color, 0.35), color, s.r);
    return mix(caveWall(plane(world)), color, smoothstep(0.35, 0.6, s.g));
}

vec3 shade(vec3 albedo, vec3 n, vec3 p, vec2 hatchPos) {
    float lit = smoothstep(0.02, 0.18, dot(n, F.sunDir.xyz)) * shadow(p);
    return albedo * (F.ambient.rgb + F.sunColor.rgb * lit * 0.75 + pointLights(p, n));
}
