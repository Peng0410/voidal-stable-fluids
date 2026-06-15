#version 410 core
// Particle update pass: run with GL_RASTERIZER_DISCARD and captured via
// transform feedback into a second VBO (ping-pong). This is the GL 4.1
// substitute for compute-shader particle simulation (unavailable on macOS).

layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aVel;
layout(location = 2) in vec2 aHome;
layout(location = 3) in vec3 aColor;
layout(location = 4) in float aType; // 0 = buddha dust, 1 = dune sand, 2 = ambient erosion sand

out vec2 tfPos;
out vec2 tfVel;
out vec2 tfHome;
out vec3 tfColor;
out float tfType;

uniform sampler2D uVelocityField; // fluid velocity, sampled in [0,1] UV space
uniform float uDt;
uniform float uSpringK;
uniform float uFluidInfluence;
uniform float uDamping;
uniform float uGravity;
uniform float uFloorY;
uniform float uTime;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 pos = aPos;
    vec2 vel = aVel;

    if (aType < 0.5) {
        // Buddha dust: advected by the fluid, gently pulled back to its
        // "home" position by a spring so disturbed dust reforms the image.
        // The image is always complete -- no dust particle is ever removed
        // or converted, so it never looks like it's missing chunks.
        vec2 fluidVel = texture(uVelocityField, clamp(pos, 0.0, 1.0)).xy;
        vec2 spring = (aHome - pos) * uSpringK;
        vel = vel * uDamping + (fluidVel * uFluidInfluence + spring) * uDt;
        pos += vel * uDt;

        pos = clamp(pos, vec2(0.0), vec2(1.0));
    } else if (aType < 1.5) {
        // Dune sand: simple gravity + floor collision, settles into a pile.
        // aHome.y stores a per-particle floor offset so the pile has shape.
        float floorLevel = uFloorY + aHome.y;
        vel.y -= uGravity * uDt;
        vel.y = max(vel.y, -0.25); // cap fall speed: reads as drifting down, not dropping
        pos += vel * uDt;
        if (pos.y < floorLevel) {
            pos.y = floorLevel;
            vel = vec2(0.0);
        }
        pos.x = clamp(pos.x, 0.0, 1.0);
    } else {
        // Ambient erosion sand: a small fixed pool of grains that
        // continuously cycle -- each falls from a point on the
        // silhouette's edge (aHome, set in ParticleSystem) down into the
        // pile, rests, then resets back to its spawn point to fall again.
        // This conveys an ongoing sense of decay/crumbling without ever
        // removing particles from the image itself.
        float h = hash21(aHome * 91.7 + 3.1);
        float h2 = hash21(aHome * 53.1 + 7.7);
        float h3 = hash21(aHome * 17.3 + 1.5);

        float cycle = 3.0 + h * 4.0; // 3-7s, staggered per particle
        float t = mod(uTime + h * 137.0, cycle);
        float floorLevel = uFloorY + h2 * 0.10;

        if (t < uDt) {
            // Kick-off: a horizontal "outward" shove (away from the figure's
            // x-center) plus a per-grain random angle for variety. No
            // upward bias -- the grain sheds laterally off the silhouette
            // edge and gravity takes over from there.
            pos = aHome;
            float outwardX = (aHome.x > 0.5) ? 1.0 : -1.0;
            float angle = h3 * 6.2831;
            vel = vec2(outwardX * 0.05 + cos(angle) * 0.025,
                       sin(angle) * 0.015);
        } else if (pos.y > floorLevel) {
            // Gentle gravity + low terminal speed: floaty descent, roughly
            // half the dune's settling speed.
            vel.y -= uGravity * 0.45 * uDt;
            vel.y = max(vel.y, -0.13);

            // Falling-leaf lateral sway. Two oscillators at different
            // per-grain frequencies and phases produce non-periodic,
            // chaotic-looking trajectories.
            float swayA = sin(uTime * (1.6 + h  * 2.2) + h3 * 6.28) * 0.42;
            float swayB = cos(uTime * (0.8 + h2 * 1.4) + h  * 4.70) * 0.25;
            vel.x += (swayA + swayB) * uDt;

            vel.x *= 0.94;
            pos += vel * uDt;

            if (pos.y < floorLevel) {
                pos.y = floorLevel;
                vel = vec2(0.0);
            }
        }
        // else: resting on the pile until the cycle resets it
    }

    tfPos = pos;
    tfVel = vel;
    tfHome = aHome;
    tfColor = aColor;
    tfType = aType;
}
