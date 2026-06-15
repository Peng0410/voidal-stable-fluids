#version 410 core
// Unused - rasterization is disabled during the transform-feedback update pass,
// but a fragment shader stage is still required for program linking.
out vec4 outColor;
void main() {
    outColor = vec4(0.0);
}
