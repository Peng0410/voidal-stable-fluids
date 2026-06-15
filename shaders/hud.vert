#version 410 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aColor;

uniform vec2 uScreenSize;

out vec4 vColor;

void main() {
    vec2 ndc = (aPos.xy / uScreenSize) * 2.0 - 1.0;
    ndc.y = -ndc.y; // stb_easy_font uses a top-left origin with y growing down
    gl_Position = vec4(ndc, 0.0, 1.0);
    vColor = aColor;
}
