#version 410 core
in vec2 vUV;
out vec4 outColor;
uniform sampler2D uScene;

void main() {
    vec3 c = texture(uScene, vUV).rgb;
    // Reinhard so structure is visible even where values are very large.
    outColor = vec4(c / (c + vec3(1.0)), 1.0);
}
