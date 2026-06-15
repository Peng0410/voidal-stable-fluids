#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uVelocity;
uniform sampler2D uCurl;
uniform vec2 uTexelSize;
uniform float uCurlStrength;
uniform float uDt;

void main() {
    float L = texture(uCurl, vUV - vec2(uTexelSize.x, 0.0)).x;
    float R = texture(uCurl, vUV + vec2(uTexelSize.x, 0.0)).x;
    float B = texture(uCurl, vUV - vec2(0.0, uTexelSize.y)).x;
    float T = texture(uCurl, vUV + vec2(0.0, uTexelSize.y)).x;
    float C = texture(uCurl, vUV).x;

    vec2 force = 0.5 * vec2(abs(T) - abs(B), abs(R) - abs(L));
    force /= max(length(force), 1e-5);
    force *= uCurlStrength * C;
    force.y *= -1.0;

    vec2 vel = texture(uVelocity, vUV).xy;
    vel += force * uDt;
    outColor = vec4(vel, 0.0, 1.0);
}
