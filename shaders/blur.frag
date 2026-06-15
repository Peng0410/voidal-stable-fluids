#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uTex;
uniform vec2 uTexelSize;
uniform vec2 uDirection; // (1,0) horizontal, (0,1) vertical

void main() {
    // 9-tap Gaussian blur.
    float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 result = texture(uTex, vUV).rgb * weights[0];
    for (int i = 1; i < 5; i++) {
        vec2 offset = uDirection * uTexelSize * float(i);
        result += texture(uTex, vUV + offset).rgb * weights[i];
        result += texture(uTex, vUV - offset).rgb * weights[i];
    }
    outColor = vec4(result, 1.0);
}
