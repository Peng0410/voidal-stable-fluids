#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include "Shader.h"

// GPU particle system updated via transform feedback (GL 3.0+, works on
// macOS's GL 4.1 core profile where compute shaders / SSBOs are unavailable).
//
// Two kinds of particles share one buffer:
//  - "buddha dust" (type 0): seeded from a face image, advected by the fluid
//    velocity field and pulled back toward a "home" position so the face
//    can reform after being disturbed.
//  - "sand" (type 1): falls under gravity and settles at the bottom of the
//    box, forming a dune.
class ParticleSystem {
public:
    // buddhaImagePath: grayscale/alpha image used to seed the buddha dust.
    // maxBuddhaParticles caps how many bright pixels are sampled.
    // boxWidth/boxHeight should match Renderer's box dimensions: particle
    // positions are stored in normalized [0,1]^2 sim space but the box
    // isn't square, so the image's aspect ratio must be corrected by
    // boxHeight/boxWidth to avoid stretching.
    void init(const std::string& buddhaImagePath, int maxBuddhaParticles, int sandParticles,
              float boxWidth, float boxHeight);
    void destroy();

    // Re-seeds the buddha dust from a new image (e.g. user-uploaded photo),
    // keeping the same shaders and sand particle count.
    void reload(const std::string& buddhaImagePath);

    void update(float dt, float time, GLuint velocityFieldTex);
    void render(const glm::mat4& viewProj, float boxWidth, float boxHeight);

    int totalCount() const { return count; }
    int countSandForDebug() const;

private:
    static const int FLOATS_PER_PARTICLE = 10; // pos(2) vel(2) home(2) color(3) type(1)

    GLuint vbo[2] = {0, 0};
    GLuint vao[2] = {0, 0};
    int current = 0;
    int count = 0;

    int maxBuddhaParticles = 0;
    int sandParticleCount = 0;
    float boxWidth = 1.6f;
    float boxHeight = 2.0f;

    std::vector<float> buildParticleData(const std::string& buddhaImagePath) const;

    Shader updateShader;
    Shader renderShader;

    float springK = 9.0f;
    float fluidInfluence = 0.35f;
    float damping = 0.94f;
    float gravity = 0.6f;
    float floorY = 0.04f;
    float pointSize = 3.0f;

    void setupVAO(GLuint vaoId, GLuint vboId);
};
