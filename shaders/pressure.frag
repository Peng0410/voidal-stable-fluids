#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uPressure;
uniform sampler2D uDivergence;
uniform vec2 uTexelSize;

void main() {
    float L = texture(uPressure, vUV - vec2(uTexelSize.x, 0.0)).x;
    float R = texture(uPressure, vUV + vec2(uTexelSize.x, 0.0)).x;
    float B = texture(uPressure, vUV - vec2(0.0, uTexelSize.y)).x;
    float T = texture(uPressure, vUV + vec2(0.0, uTexelSize.y)).x;
    float divergence = texture(uDivergence, vUV).x;

    float p = (L + R + B + T - divergence) * 0.25;
    outColor = vec4(p, 0.0, 0.0, 1.0);
}
