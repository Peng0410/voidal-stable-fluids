#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <utility>
#include "Shader.h"

// A single render-target texture + FBO.
struct FluidTarget {
    GLuint fbo = 0;
    GLuint tex = 0;
    int width = 0, height = 0;
};

// Ping-pong pair of FluidTargets (read from one, write to the other, then swap).
struct DoubleFluidTarget {
    FluidTarget a, b;
    FluidTarget& read() { return a; }
    FluidTarget& write() { return b; }
    const FluidTarget& read() const { return a; }
    void swap() { std::swap(a, b); }
};

// 2D Stable Fluids solver implemented with fragment-shader ping-pong FBOs
// (OpenGL 4.1 core has no compute shaders on macOS, so this uses the
// classic GPU Gems / semi-Lagrangian advection + Jacobi pressure approach).
class FluidSolver {
public:
    void init(int simWidth, int simHeight);
    void destroy();

    // Advance the simulation by dt seconds.
    void step(float dt);

    // Inject velocity + dye at a normalized [0,1] position with a given
    // direction/strength and color. radius is in normalized units.
    void splat(glm::vec2 posNorm, glm::vec2 velocity, glm::vec3 color, float radius);

    GLuint velocityTexture() const { return velocity.read().tex; }
    GLuint dyeTexture() const { return dye.read().tex; }

    int width() const { return simW; }
    int height() const { return simH; }

private:
    int simW = 0, simH = 0;

    DoubleFluidTarget velocity;
    DoubleFluidTarget dye;
    DoubleFluidTarget pressure;
    FluidTarget divergenceT;
    FluidTarget curlT;

    GLuint quadVAO = 0, quadVBO = 0;

    Shader splatShader;
    Shader advectShader;
    Shader divergenceShader;
    Shader pressureShader;
    Shader gradientSubtractShader;
    Shader curlShader;
    Shader vorticityShader;

    // tunables
    float velocityDissipation = 0.985f;
    float dyeDissipation = 0.985f;
    float pressureIterations = 30;
    float curlStrength = 5.0f;

    FluidTarget createTarget(int w, int h, GLint internalFormat, GLenum format, GLenum type, GLenum filter);
    void blit(FluidTarget& target);
    void renderQuad();
};
