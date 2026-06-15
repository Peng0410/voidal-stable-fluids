#version 410 core
in vec2 vUV;
in float vFace;
in float vDepthT;
out vec4 outColor;

uniform float uTime;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
float fbm(vec2 p) {
    float v = 0.0, amp = 0.5;
    for (int i = 0; i < 5; i++) { v += amp * vnoise(p); p *= 2.0; amp *= 0.5; }
    return v;
}

void main() {
    // Per-face base grays (Cornell-box style): giving each plane a slightly
    // different shade makes the recess read as 3D before any lighting. Kept
    // neutral/grayscale per the desired palette.
    float base;
    if (vFace < 0.5)      base = 0.085; // back wall
    else if (vFace < 1.5) base = 0.130; // floor (catches the most light)
    else if (vFace < 2.5) base = 0.045; // ceiling (darkest)
    else if (vFace < 3.5) base = 0.070; // left wall
    else                  base = 0.110; // right wall

    // Soft contact-shadow toward each wall's borders so the corners where
    // walls meet go dark -- the main ambient-occlusion depth cue.
    float ao = smoothstep(0.0, 0.32, vUV.x) * smoothstep(1.0, 0.68, vUV.x)
             * smoothstep(0.0, 0.32, vUV.y) * smoothstep(1.0, 0.68, vUV.y);
    float shade = base * mix(0.30, 1.0, ao);

    // Brighter toward the front opening (rim light), darker deep inside.
    shade *= mix(1.2, 0.6, vDepthT);

    vec3 color = vec3(shade);

    // Drifting dusty haze across the walls, strongest on the back wall, so the
    // background has visible cloudy structure and motion instead of flat gray.
    float t = uTime * 0.02;
    float n = mix(fbm(vUV * 3.0 + vec2(t, t * 0.6)),
                  fbm(vUV * 7.0 - vec2(t * 0.7, t * 0.3)), 0.5);
    float cloudAmt = (vFace < 0.5) ? 0.16 : 0.05;
    color += vec3(n - 0.45) * cloudAmt;

    // Back wall: a soft glow halo behind the figure for separation.
    if (vFace < 0.5) {
        float glow = smoothstep(0.6, 0.0, length(vUV - vec2(0.5, 0.55)));
        color += vec3(0.055) * glow;
    }

    // Fine grain everywhere.
    float g = hash(vUV * vec2(640.0, 640.0) + fract(uTime) * 71.0) - 0.5;
    color += g * 0.010;

    outColor = vec4(max(color, 0.0), 1.0);
}
