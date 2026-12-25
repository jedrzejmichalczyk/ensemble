// Which of a pixel's four samples get painted. Thins a thing without having to sort it.
#ifdef BROWSER
layout(location = 7) out uint oCover;   // cmake/Wgsl.cmake turns this into the sample mask, which naga cannot write
#define COVER(bits) oCover = uint(bits)
#else
#define COVER(bits) gl_SampleMask[0] = bits
#endif

void thin(float opacity) {
    if (opacity < 0.995) {
        ivec2 at = ivec2(gl_FragCoord.xy) & 1;      // four neighbours share the rounding: sixteen even steps, and no grain
        int some = int(opacity * 4.0 + (float((at.x ^ at.y) * 2 + at.y) + 0.5) * 0.25);
        if (some == 0) discard;
        COVER((((1 << some) - 1) * 17) >> (int(gl_FragCoord.x + gl_FragCoord.y * 2.0) & 3));
    } else COVER(~0);
}

// Leaves alone the sample that a thing thinned out to a quarter would paint.
void besidesGauze() { COVER(~(17 >> (int(gl_FragCoord.x + gl_FragCoord.y * 2.0) & 3)) & 15); }
