// From light to a finished picture, for the valley and for portraits alike.

// A film curve: deep blacks, a long shoulder, so fire can be bright without the land being pale.
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

vec3 develop(vec3 c) {
    c = film(c * mix(1.45, 1.75, F.sunColor.w));
    c = pow(c, vec3(1.0 / 1.12));
    // little colour in the land, so that blood, ochre and fire have it to themselves
    float l = dot(c, vec3(0.3, 0.59, 0.11)), warm = smoothstep(0.04, 0.35, c.r - c.b);
    c = max(mix(vec3(l), c, mix(F.low.w, 1.04, warm)), 0.0);
    c *= mix(F.low.rgb, F.high.rgb, smoothstep(0.06, 0.50, l));     // cold shade, warm light, as the hour has it: see palette.h
    return mix(c, c * c * (3.0 - 2.0 * c), F.high.w);
}
