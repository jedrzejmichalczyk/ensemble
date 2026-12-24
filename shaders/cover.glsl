// Which of a pixel's four samples get painted. Thins a thing without having to sort it.
#ifdef BROWSER
layout(location = 7) out uint oCover;   // cmake/Wgsl.cmake turns this into the sample mask, which naga cannot write
#define COVER(bits) oCover = uint(bits)
#else
#define COVER(bits) gl_SampleMask[0] = bits
#endif

void thin(float opacity) {
    if (opacity < 0.995) {
        int some = int(opacity * 4.0 + hash(floor(gl_FragCoord.xy)));
        if (some == 0) discard;
        COVER((((1 << some) - 1) * 17) >> (int(gl_FragCoord.x + gl_FragCoord.y * 2.0) & 3));
    } else COVER(~0);
}
