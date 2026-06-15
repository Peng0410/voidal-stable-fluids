#version 410 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aVel;
layout(location = 2) in vec2 aHome;
layout(location = 3) in vec3 aColor;
layout(location = 4) in float aType;

out vec3 vColor;
out float vType;
out float vSpeed;

uniform mat4 uViewProj;
uniform float uPointSize;
uniform float uBoxWidth;
uniform float uBoxHeight;

void main() {
    // Map simulation-space [0,1]^2 onto a vertical plane centered in the box.
    float x = (aPos.x - 0.5) * uBoxWidth;
    float y = (aPos.y - 0.5) * uBoxHeight;
    vec3 worldPos = vec3(x, y, 0.0);

    gl_Position = uViewProj * vec4(worldPos, 1.0);

    float speed = length(aVel);
    float sizeBoost = 1.0 + clamp(speed * 4.0, 0.0, 2.0);

    gl_PointSize = uPointSize * sizeBoost * (aType < 0.5 ? 1.0 : 0.85);

    vColor = aColor;
    vType  = aType;
    vSpeed = speed;
}
