#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uScene;
uniform float uThreshold;

void main() {
    vec3 c = clamp(texture(uScene, vUV).rgb, 0.0, 8.0);
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float w = max(lum - uThreshold, 0.0);
    outColor = vec4(c * (w / max(lum, 1e-5)), 1.0);
}
