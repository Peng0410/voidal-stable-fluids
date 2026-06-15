#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uBloomStrength;
uniform float uExposure;
uniform float uTime;

vec3 acesTonemap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453123);
}

void main() {
    vec3 scene = clamp(texture(uScene, vUV).rgb, 0.0, 8.0);
    vec3 bloom = texture(uBloom, vUV).rgb;
    vec3 color = scene + bloom * uBloomStrength;
    color *= uExposure;
    color = acesTonemap(color);

    // Faint neutral ambient glow rising from the center, so the background
    // reads as a dim space rather than flat black.
    vec2 c = vUV - vec2(0.5, 0.35);
    float depthGlow = 1.0 - smoothstep(0.0, 0.85, length(c));
    color += vec3(0.022, 0.023, 0.026) * depthGlow;

    // Soft vignette to darken the edges and add depth/dimension.
    float vig = smoothstep(1.0, 0.35, length(vUV - 0.5));
    color *= mix(0.82, 1.0, vig);

    // Subtle animated film grain for texture in dark areas.
    float grain = hash(vUV * vec2(1920.0, 1080.0) + fract(uTime) * 173.0) - 0.5;
    color += grain * 0.025;

    outColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
