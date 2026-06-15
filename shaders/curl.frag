#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uVelocity;
uniform vec2 uTexelSize;

void main() {
    float L = texture(uVelocity, vUV - vec2(uTexelSize.x, 0.0)).y;
    float R = texture(uVelocity, vUV + vec2(uTexelSize.x, 0.0)).y;
    float B = texture(uVelocity, vUV - vec2(0.0, uTexelSize.y)).x;
    float T = texture(uVelocity, vUV + vec2(0.0, uTexelSize.y)).x;
    float vorticity = (R - L) - (T - B);
    outColor = vec4(0.5 * vorticity, 0.0, 0.0, 1.0);
}
