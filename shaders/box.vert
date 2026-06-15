#version 410 core
// Edge ribbon: each seam is drawn as a screen-space-thickened quad strip
// instead of a 1-px GL_LINES rasterized line. Per-vertex attributes carry
// the edge's two world endpoints (A,B), a side sign (-1/+1) and a parametric
// position t (0 at A, 1 at B) so the vertex shader can extrude the line
// perpendicular to its screen direction with a fixed pixel width.
layout(location = 0) in vec3 aA;
layout(location = 1) in vec3 aB;
layout(location = 2) in float aSide;
layout(location = 3) in float aT;

uniform mat4 uViewProj;
uniform vec2 uScreenSize;    // viewport (px)
uniform float uHalfWidthPx;  // half ribbon width (px)
uniform float uZBack;
uniform float uZFront;

out float vSide;     // -1..+1 across the ribbon (for soft cross-section)
out float vDist;     // arc length along the edge (for length modulation)
out float vDepthT;   // 0 at the front opening, 1 deep at the back wall

void main() {
    vec3 worldPos = mix(aA, aB, aT);
    vec4 clipP = uViewProj * vec4(worldPos, 1.0);
    vec4 clipA = uViewProj * vec4(aA, 1.0);
    vec4 clipB = uViewProj * vec4(aB, 1.0);

    // Screen-space direction of the edge, then a perpendicular for extrusion.
    // Working in pixels makes the line a uniform thickness regardless of
    // depth, so distant receding seams don't shrink to a single aliased pixel.
    vec2 ndcA = clipA.xy / max(clipA.w, 1e-4);
    vec2 ndcB = clipB.xy / max(clipB.w, 1e-4);
    vec2 screenDir = (ndcB - ndcA) * (uScreenSize * 0.5);
    vec2 dir = normalize(screenDir + vec2(1e-5, 0.0));
    vec2 perp = vec2(-dir.y, dir.x);

    // Convert a pixel offset back into clip space: ndcOffset = 2*px/screen,
    // and (multiplying clip.xy by w cancels the perspective divide later).
    vec2 ndcOffset = perp * aSide * uHalfWidthPx * 2.0 / uScreenSize;
    clipP.xy += ndcOffset * clipP.w;

    gl_Position = clipP;
    vSide = aSide;
    vDist = aT * length(aB - aA);
    vDepthT = clamp((uZFront - worldPos.z) / (uZFront - uZBack), 0.0, 1.0);
}
