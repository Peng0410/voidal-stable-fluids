#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>
#include "Shader.h"

// Owns the "holy reliquary box" scene geometry plus an HDR scene buffer
// and a simple bloom/glow post-process pipeline.
class Renderer {
public:
    void init(int screenWidth, int screenHeight);
    void destroy();
    void resize(int screenWidth, int screenHeight);

    // Bind the HDR scene framebuffer and clear it. Call before drawing
    // the box + particles.
    void beginScene();

    // Draw the recessed "shadow box" room (solid shaded back wall + floor,
    // ceiling and side walls) that the dust figure sits inside, giving real
    // 3D spatial depth instead of a flat frame.
    void drawRoom(const glm::mat4& viewProj, float time);

    // Run bloom extraction/blur and composite the HDR scene to the screen.
    void composite(float time);

    // Debug: blit the raw HDR scene to the screen with no bloom/tonemap.
    void compositeRaw();

    glm::mat4 computeViewProj() const;

    // Debug accessors for inspecting the HDR scene buffer.
    GLuint sceneTextureForDebug() const { return sceneTex; }
    int sceneWidthForDebug() const { return screenW; }
    int sceneHeightForDebug() const { return screenH; }

    float boxWidth = 1.6f;
    float boxHeight = 2.0f;
    float boxDepth = 1.6f;

private:
    int screenW = 0, screenH = 0;

    // HDR scene target
    GLuint sceneFBO = 0, sceneTex = 0, sceneDepth = 0;

    // Bloom (half-resolution ping-pong)
    GLuint bloomFBO[2] = {0, 0};
    GLuint bloomTex[2] = {0, 0};
    int bloomW = 0, bloomH = 0;

    GLuint quadVAO = 0, quadVBO = 0;
    GLuint roomVAO = 0, roomVBO = 0;
    int roomVertexCount = 0;
    GLuint edgeVAO = 0, edgeVBO = 0;
    int edgeVertexCount = 0;

    Shader roomShader;
    Shader edgeShader;
    Shader brightShader;
    Shader blurShader;
    Shader compositeShader;
    Shader debugRawShader;

    float bloomThreshold = 0.2f;
    float bloomStrength = 1.2f;
    float exposure = 1.3f;

    void createSceneTargets();
    void createBloomTargets();
    void renderQuad();
};
