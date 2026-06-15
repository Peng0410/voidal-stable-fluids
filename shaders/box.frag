#version 410 core
in float vSide;
in float vDist;
in float vDepthT;
out vec4 outColor;

uniform vec3 uColor;
uniform float uTime;

float h1(float x) { return fract(sin(x * 12.9898) * 43758.5453); }
float n1(float x) {
    float i = floor(x), f = fract(x);
    float u = f * f * (3.0 - 2.0 * f);
    return mix(h1(i), h1(i + 1.0), u);
}
float fbm1(float x) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { v += a * n1(x); x *= 2.0; a *= 0.5; }
    return v;
}

void main() {
    // Gaussian-ish cross-section: bright down the center, feathering smoothly
    // to zero at the ribbon edges. This is what turns the strip into a soft
    // line of light instead of a hard-edged rectangle, and lets the bloom pass
    // pick it up as a gentle halo rather than a sharp seam.
    float s = abs(vSide);
    float core = exp(-s * s * 4.2);
    float halo = exp(-s * s * 1.4) * 0.18;
    float cross = core + halo;

    // Depth shape along the edge: brightest at mid-depth, dimmer at the back
    // wall (atmospheric recession) AND at the front opening (so the corner
    // seams dissolve toward the camera and don't cage the figure). Floor is
    // raised to 0.50 so the back-wall verticals still register clearly --
    // they're what gives the recess its sense of being a real boxed space.
    float dShape = smoothstep(0.0, 0.30, vDepthT) * smoothstep(1.0, 0.55, vDepthT);
    float depthFade = mix(0.50, 1.0, dShape);

    // Long-wavelength "ink running thin" dropouts: a few soft fade regions
    // per edge that slowly migrate over time. This is what replaces an
    // unbroken solid line with one that breathes -- like a brushstroke
    // where the ink occasionally runs dry. Crucially, the dropouts mean
    // that on input images where the back-wall verticals graze the
    // silhouette, the line doesn't slice across as a hard bar; it fades
    // and reappears, integrating with the dust instead of cutting it.
    float lo = fbm1(vDist * 1.5 + uTime * 0.06 + 31.0);
    float dashes = smoothstep(0.06, 0.46, lo);

    // Mid-frequency erosion -- gives the visible runs of line some
    // hand-worn intensity variation, never a flat painted line.
    float worn = 0.72 + 0.28 * fbm1(vDist * 3.4 + 11.0 + uTime * 0.03);

    // Slow drift -- a wandering brightness pulse so the seam feels lit by
    // moving atmosphere rather than printed onto the wall.
    float drift = 0.85 + 0.15 * n1(vDist * 0.7 - uTime * 0.10);

    float a = cross * depthFade * dashes * worn * drift;

    // Subtle aerial-perspective tint: warmer toward mid-depth (where the
    // figure sits), cooler at the back wall and front opening.
    vec3 warm = uColor * vec3(1.05, 0.98, 0.86);
    vec3 cool = uColor * vec3(0.82, 0.88, 1.00);
    vec3 tinted = mix(cool, warm, dShape);

    outColor = vec4(tinted * a, a);
}
