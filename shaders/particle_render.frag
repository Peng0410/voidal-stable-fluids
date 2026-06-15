#version 410 core
in vec3 vColor;
in float vType;
in float vSpeed;
out vec4 outColor;

void main() {
    vec2 d = gl_PointCoord - vec2(0.5);
    float dist = length(d) * 2.0;
    float alpha = smoothstep(1.0, 0.0, dist);
    alpha = pow(alpha, 1.5);

    // Intensities:
    //  - Buddha dust (type 0): carries the figure.
    //  - Dune sand (type 1): always dim; dense additive overlap would
    //    otherwise blow out into bloom hot spots.
    //  - Ambient sand (type 2): dim at rest, mildly brighter when in
    //    motion so the eye picks out drifting grains against the pile.
    float intensity;
    if (vType < 0.5) {
        intensity = 0.55;
    } else if (vType < 1.5) {
        intensity = 0.07;
    } else {
        intensity = mix(0.07, 0.26, smoothstep(0.005, 0.12, vSpeed));
    }

    outColor = vec4(vColor * alpha * intensity, alpha);
}
