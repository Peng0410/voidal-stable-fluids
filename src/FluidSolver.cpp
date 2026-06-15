#include "FluidSolver.h"
#include <iostream>

FluidTarget FluidSolver::createTarget(int w, int h, GLint internalFormat, GLenum format, GLenum type, GLenum filter) {
    FluidTarget t;
    t.width = w;
    t.height = h;

    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "FluidSolver: framebuffer incomplete (status 0x" << std::hex << status << ")" << std::dec << std::endl;
    }

    // Clear to zero on creation.
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return t;
}

void FluidSolver::init(int simWidth, int simHeight) {
    simW = simWidth;
    simH = simHeight;

    velocity.a = createTarget(simW, simH, GL_RG32F, GL_RG, GL_FLOAT, GL_LINEAR);
    velocity.b = createTarget(simW, simH, GL_RG32F, GL_RG, GL_FLOAT, GL_LINEAR);

    dye.a = createTarget(simW, simH, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
    dye.b = createTarget(simW, simH, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);

    pressure.a = createTarget(simW, simH, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);
    pressure.b = createTarget(simW, simH, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);

    divergenceT = createTarget(simW, simH, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);
    curlT = createTarget(simW, simH, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);

    // Fullscreen quad covering NDC [-1,1].
    float quadVerts[] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
        -1.0f,  1.0f,
         1.0f,  1.0f,
    };
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindVertexArray(0);

    splatShader = Shader("shaders/fullscreen.vert", "shaders/splat.frag");
    advectShader = Shader("shaders/fullscreen.vert", "shaders/advect.frag");
    divergenceShader = Shader("shaders/fullscreen.vert", "shaders/divergence.frag");
    pressureShader = Shader("shaders/fullscreen.vert", "shaders/pressure.frag");
    gradientSubtractShader = Shader("shaders/fullscreen.vert", "shaders/gradient_subtract.frag");
    curlShader = Shader("shaders/fullscreen.vert", "shaders/curl.frag");
    vorticityShader = Shader("shaders/fullscreen.vert", "shaders/vorticity.frag");
}

void FluidSolver::destroy() {
    auto delTarget = [](FluidTarget& t) {
        if (t.tex) glDeleteTextures(1, &t.tex);
        if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
    };
    delTarget(velocity.a); delTarget(velocity.b);
    delTarget(dye.a); delTarget(dye.b);
    delTarget(pressure.a); delTarget(pressure.b);
    delTarget(divergenceT);
    delTarget(curlT);
    if (quadVAO) glDeleteVertexArrays(1, &quadVAO);
    if (quadVBO) glDeleteBuffers(1, &quadVBO);
}

void FluidSolver::renderQuad() {
    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

void FluidSolver::blit(FluidTarget& target) {
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    glViewport(0, 0, target.width, target.height);
    renderQuad();
}

void FluidSolver::splat(glm::vec2 posNorm, glm::vec2 velocityVal, glm::vec3 color, float radius) {
    float aspect = (float)simW / (float)simH;

    // Splat into velocity field.
    splatShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    splatShader.setInt("uTarget", 0);
    splatShader.setVec2("uPoint", posNorm);
    splatShader.setVec3("uValue", glm::vec3(velocityVal, 0.0f));
    splatShader.setFloat("uRadius", radius);
    splatShader.setFloat("uAspect", aspect);
    blit(velocity.write());
    velocity.swap();

    // Splat into dye field (adds glowing color).
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, dye.read().tex);
    splatShader.setInt("uTarget", 0);
    splatShader.setVec2("uPoint", posNorm);
    splatShader.setVec3("uValue", color);
    splatShader.setFloat("uRadius", radius);
    splatShader.setFloat("uAspect", aspect);
    blit(dye.write());
    dye.swap();
}

void FluidSolver::step(float dt) {
    glDisable(GL_BLEND);
    glm::vec2 texelSize(1.0f / simW, 1.0f / simH);

    // --- Curl ---
    curlShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    curlShader.setInt("uVelocity", 0);
    curlShader.setVec2("uTexelSize", texelSize);
    blit(curlT);

    // --- Vorticity confinement ---
    vorticityShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    vorticityShader.setInt("uVelocity", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, curlT.tex);
    vorticityShader.setInt("uCurl", 1);
    vorticityShader.setVec2("uTexelSize", texelSize);
    vorticityShader.setFloat("uCurlStrength", curlStrength);
    vorticityShader.setFloat("uDt", dt);
    blit(velocity.write());
    velocity.swap();

    // --- Divergence ---
    divergenceShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    divergenceShader.setInt("uVelocity", 0);
    divergenceShader.setVec2("uTexelSize", texelSize);
    blit(divergenceT);

    // --- Pressure solve (Jacobi) ---
    // Clear pressure each frame for stability (could persist for faster convergence).
    glBindFramebuffer(GL_FRAMEBUFFER, pressure.read().fbo);
    glViewport(0, 0, simW, simH);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    pressureShader.use();
    pressureShader.setVec2("uTexelSize", texelSize);
    for (int i = 0; i < (int)pressureIterations; i++) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pressure.read().tex);
        pressureShader.setInt("uPressure", 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, divergenceT.tex);
        pressureShader.setInt("uDivergence", 1);
        blit(pressure.write());
        pressure.swap();
    }

    // --- Subtract pressure gradient ---
    gradientSubtractShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pressure.read().tex);
    gradientSubtractShader.setInt("uPressure", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    gradientSubtractShader.setInt("uVelocity", 1);
    gradientSubtractShader.setVec2("uTexelSize", texelSize);
    blit(velocity.write());
    velocity.swap();

    // --- Advect velocity ---
    advectShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    advectShader.setInt("uVelocity", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    advectShader.setInt("uSource", 1);
    advectShader.setVec2("uTexelSize", texelSize);
    advectShader.setFloat("uDt", dt);
    advectShader.setFloat("uDissipation", velocityDissipation);
    blit(velocity.write());
    velocity.swap();

    // --- Advect dye ---
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocity.read().tex);
    advectShader.setInt("uVelocity", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, dye.read().tex);
    advectShader.setInt("uSource", 1);
    advectShader.setVec2("uTexelSize", texelSize);
    advectShader.setFloat("uDt", dt);
    advectShader.setFloat("uDissipation", dyeDissipation);
    blit(dye.write());
    dye.swap();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
