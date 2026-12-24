#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) flat in vec4 vInfo;
layout(location = 0) out vec4 oColor;
void main() {
    if (vInfo.x < 0.995) {  // thin a thing by covering only some of a pixel's four samples
        int some = int(vInfo.x * 4.0 + hash(floor(gl_FragCoord.xy)));
        if (some == 0) discard;
        gl_SampleMask[0] = (((1 << some) - 1) * 17) >> (int(gl_FragCoord.x + gl_FragCoord.y * 2.0) & 3);
    } else gl_SampleMask[0] = ~0;
    if (vWorld.y > vInfo.y || vInfo.z > 0.5) discard;
    oColor = vec4(fogOfWar(INK * 0.55 * (0.4 + F.ambient.rgb), vWorld, 1.0), nearness(vWorld));
}
