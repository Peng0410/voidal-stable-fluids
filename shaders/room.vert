#version 410 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in float aFace;

uniform mat4 uViewProj;
uniform float uZBack;
uniform float uZFront;

out vec2 vUV;
out float vFace;
out float vDepthT; // 0 at the front opening, 1 deep at the back wall

void main() {
    gl_Position = uViewProj * vec4(aPos, 1.0);
    vUV = aUV;
    vFace = aFace;
    vDepthT = clamp((uZFront - aPos.z) / (uZFront - uZBack), 0.0, 1.0);
}
