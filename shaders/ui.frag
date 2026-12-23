#version 450
layout(set = 2, binding = 0) uniform sampler2D fontMap;
layout(set = 2, binding = 1) uniform sampler2D glyphMap;
layout(set = 2, binding = 2) uniform sampler2D minimap;   // rgba, already fogged, one texel per tile
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in vec4 vShape;                 // kind, radius, size
layout(location = 3) in vec2 vPos;
layout(location = 0) out vec4 oColor;                     // premultiplied
void main() {
    int kind = int(vShape.x + 0.5);
    vec4 c = vColor;
    if (kind == 1) c.a *= texture(fontMap, vUv).r;
    else if (kind == 2) c.a *= texture(glyphMap, vUv).r;
    else if (kind == 3) c.rgb *= vec3(0.20, 0.15, 0.11);
    else if (kind == 4) c.rgb *= texture(minimap, vUv).rgb;
    else if (kind == 5) {
        vec2 d = min(vUv, 1.0 - vUv) * vShape.zw;
        if (min(d.x, d.y) > vShape.y) discard;
    }
    oColor = vec4(c.rgb * c.a, c.a);
}
