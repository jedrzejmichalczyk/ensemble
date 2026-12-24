#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in uvec4 aGrain;
layout(location = 3) in vec4 aColor;
layout(location = 4) in vec4 iRow0;
layout(location = 5) in vec4 iRow1;
layout(location = 6) in vec4 iRow2;
layout(location = 7) in vec4 iTint;
layout(location = 8) in vec4 iParams;
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vColor;
layout(location = 3) out vec4 vTint;
layout(location = 4) out vec4 vParams;
layout(location = 5) out vec3 vOrigin;
layout(location = 6) out vec3 vOwn;       // the spot on the thing itself, in tiles
layout(location = 8) out vec4 vGrain;     // 7 is taken, see cover.glsl
layout(location = 9) flat out int vKind;
#include "instance.glsl"
#include "meadow.glsl"

void main() {
    vec3 p = placeVertex();
    vWorld = p;
    vNormal = normalize(rotateNormal(aNormal.xyz));
    vColor = aColor;
    vTint = iTint;
    if (aColor.a > 0.0 && aGrain.z > 13u && aGrain.z < 19u && !staged()) vTint.rgb = pow(meadowAt(vec2(iRow0.w, iRow2.w)).color, vec3(1.0 / 1.55));     // grass and heath are as the ground is: see mesh.frag
    if (aColor.a == 0.0 && aGrain.z == 15u && !staged()) {       // the leaves of trees and bushes: green, then gold, and the few that hang on are brown
        float light = dot(aColor.rgb, vec3(0.35, 0.50, 0.15));
        vColor.rgb = mix(mix(vec3(0.80, 0.62, 0.42) * light, vec3(0.88, 1.08, 0.50) * light, smoothstep(0.0, 0.5, F.lens.z)), aColor.rgb * vec3(1.16, 1.02, 0.80), smoothstep(0.55, 1.0, F.lens.w));
    }
    vParams = iParams;
    vOrigin = vec3(iRow0.w, iRow1.w, iRow2.w);
    vOwn = aPos * vec3(length(vec3(iRow0.x, iRow1.x, iRow2.x)), length(vec3(iRow0.y, iRow1.y, iRow2.y)), length(vec3(iRow0.z, iRow1.z, iRow2.z)));
    vGrain = vec4(aGrain) / 255.0;
    vKind = int(aGrain.z);
    gl_Position = F.viewProj * vec4(p, 1.0);
}
