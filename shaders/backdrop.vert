#version 410 core
// Reuses the fullscreen [-1,1] quad geometry, but places it as a real 3D
// plane at the back of the box so it reads as a distinct depth layer behind
// the particles (parallax), rather than a flat post-process tint.
layout(location = 0) in vec2 aPos;

uniform mat4 uViewProj;
uniform vec3 uCenter;
uniform vec2 uHalfExtent;

out vec2 vUV;

void main() {
    vec3 worldPos = vec3(aPos.x * uHalfExtent.x, aPos.y * uHalfExtent.y, uCenter.z) + vec3(uCenter.x, uCenter.y, 0.0);
    gl_Position = uViewProj * vec4(worldPos, 1.0);
    vUV = aPos * 0.5 + 0.5;
}
