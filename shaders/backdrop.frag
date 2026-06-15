#version 410 core
in vec2 vUV;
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
    for (int i = 0; i < 5; i++) {
        v += amp * vnoise(p);
        p *= 2.0;
        amp *= 0.5;
    }
    return v;
}

void main() {
    vec2 uv = vUV;

    // Soft radial glow centered behind the figure.
    vec2 c = (uv - vec2(0.5, 0.42)) * vec2(1.0, 1.15);
    float glow = smoothstep(0.95, 0.05, length(c));

    // Slow-drifting dust nebula: two fbm layers at different scales/speeds so
    // the back wall has cloudy depth and gentle motion instead of reading as
    // a single flat color block. Thematically this is dust hanging in the air.
    float t = uTime * 0.015;
    float n1 = fbm(uv * 3.0 + vec2(t, t * 0.6));
    float n2 = fbm(uv * 6.5 - vec2(t * 0.8, t * 0.4));
    float clouds = mix(n1, n2, 0.5);

    // Tone: deep blue base lifting toward a dusty teal in the cloud bodies,
    // with faint warm pockets where the nebula is densest, for color variety.
    vec3 deep = vec3(0.005, 0.008, 0.018);
    vec3 mid  = vec3(0.030, 0.046, 0.078);
    vec3 warm = vec3(0.070, 0.045, 0.040);
    vec3 color = mix(deep, mid, clouds);
    color += warm * pow(clouds, 3.0) * 0.7;
    color += vec3(0.040, 0.050, 0.080) * glow;
    color *= mix(0.5, 1.18, clouds); // boost contrast within the clouds

    // Vignette toward the edges for depth.
    color *= mix(0.55, 1.0, smoothstep(1.1, 0.2, length(uv - 0.5)));

    // Fine animated grain so even the dark areas have texture.
    float g = hash(uv * vec2(900.0, 900.0) + fract(uTime) * 91.0) - 0.5;
    color += g * 0.012;

    outColor = vec4(max(color, 0.0), 1.0);
}
