#version 410 core
in vec2 vUV;
out vec4 outColor;

uniform sampler2D uTarget;
uniform vec2 uPoint;     // normalized [0,1] position
uniform vec3 uValue;     // velocity (xy, z=0) or color to add
uniform float uRadius;
uniform float uAspect;   // width / height, to keep splat circular

void main() {
    vec2 p = vUV - uPoint;
    p.x *= uAspect;
    float falloff = exp(-dot(p, p) / uRadius);
    vec3 base = texture(uTarget, vUV).xyz;
    outColor = vec4(base + uValue * falloff, 1.0);
}
