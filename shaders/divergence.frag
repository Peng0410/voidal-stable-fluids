#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uVelocity;
uniform vec2 uTexelSize;

void main() {
    float L = texture(uVelocity, vUV - vec2(uTexelSize.x, 0.0)).x;
    float R = texture(uVelocity, vUV + vec2(uTexelSize.x, 0.0)).x;
    float B = texture(uVelocity, vUV - vec2(0.0, uTexelSize.y)).y;
    float T = texture(uVelocity, vUV + vec2(0.0, uTexelSize.y)).y;

    float div = 0.5 * ((R - L) + (T - B));
    outColor = vec4(div, 0.0, 0.0, 1.0);
}
