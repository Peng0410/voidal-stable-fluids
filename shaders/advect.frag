#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uVelocity;
uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform float uDt;
uniform float uDissipation;

void main() {
    vec2 vel = texture(uVelocity, vUV).xy;
    // Semi-Lagrangian backtrace: velocity is stored in grid units / second,
    // so multiply by texel size to convert to UV-space displacement.
    vec2 coord = vUV - uDt * vel * uTexelSize;
    vec4 result = texture(uSource, coord);
    outColor = uDissipation * result;
}
