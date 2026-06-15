#include "Renderer.h"
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <vector>
#include <algorithm>

void Renderer::createSceneTargets() {
    if (sceneFBO) {
        glDeleteFramebuffers(1, &sceneFBO);
        glDeleteTextures(1, &sceneTex);
        glDeleteRenderbuffers(1, &sceneDepth);
    }

    glGenTextures(1, &sceneTex);
    glBindTexture(GL_TEXTURE_2D, sceneTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, screenW, screenH, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenRenderbuffers(1, &sceneDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, screenW, screenH);

    glGenFramebuffers(1, &sceneFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepth);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "Renderer: scene framebuffer incomplete" << std::endl;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::createBloomTargets() {
    for (int i = 0; i < 2; i++) {
        if (bloomFBO[i]) {
            glDeleteFramebuffers(1, &bloomFBO[i]);
            glDeleteTextures(1, &bloomTex[i]);
        }
    }

    bloomW = std::max(1, screenW / 2);
    bloomH = std::max(1, screenH / 2);

    for (int i = 0; i < 2; i++) {
        glGenTextures(1, &bloomTex[i]);
        glBindTexture(GL_TEXTURE_2D, bloomTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, bloomW, bloomH, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glGenFramebuffers(1, &bloomFBO[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex[i], 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "Renderer: bloom framebuffer " << i << " incomplete" << std::endl;
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::init(int screenWidth, int screenHeight) {
    screenW = screenWidth;
    screenH = screenHeight;

    createSceneTargets();
    createBloomTargets();

    // Fullscreen quad for post-process passes.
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

    // Recessed "shadow box" room: 5 solid interior walls (back, floor,
    // ceiling, left, right), open on the +Z / camera-facing side. Each wall
    // is shaded in the fragment shader so the recess reads as real 3D depth
    // (perspective + per-face shading + corner ambient occlusion), instead of
    // a flat wireframe frame.
    float hw = boxWidth * 0.5f;
    float hh = boxHeight * 0.5f;
    float zBack = -boxDepth * 0.6f;
    float zFront = boxDepth * 0.4f;

    // 6 floats per vertex: pos(3), uv(2), faceId(1).
    std::vector<float> roomVerts;
    auto pushQuad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, float faceId) {
        // Two triangles (a,b,c) (a,c,d); uv corners (0,0)(1,0)(1,1)(0,1).
        glm::vec3 P[4] = {a, b, c, d};
        glm::vec2 UV[4] = {{0,0},{1,0},{1,1},{0,1}};
        int idx[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) {
            int i = idx[k];
            roomVerts.push_back(P[i].x); roomVerts.push_back(P[i].y); roomVerts.push_back(P[i].z);
            roomVerts.push_back(UV[i].x); roomVerts.push_back(UV[i].y);
            roomVerts.push_back(faceId);
        }
    };
    // back (0), floor (1), ceiling (2), left (3), right (4)
    pushQuad({-hw,-hh,zBack}, { hw,-hh,zBack}, { hw, hh,zBack}, {-hw, hh,zBack}, 0.0f);
    pushQuad({-hw,-hh,zBack}, { hw,-hh,zBack}, { hw,-hh,zFront},{-hw,-hh,zFront}, 1.0f);
    pushQuad({-hw, hh,zBack}, { hw, hh,zBack}, { hw, hh,zFront},{-hw, hh,zFront}, 2.0f);
    pushQuad({-hw,-hh,zBack}, {-hw, hh,zBack}, {-hw, hh,zFront},{-hw,-hh,zFront}, 3.0f);
    pushQuad({ hw,-hh,zBack}, { hw, hh,zBack}, { hw, hh,zFront},{ hw,-hh,zFront}, 4.0f);
    roomVertexCount = (int)(roomVerts.size() / 6);

    glGenVertexArrays(1, &roomVAO);
    glGenBuffers(1, &roomVBO);
    glBindVertexArray(roomVAO);
    glBindBuffer(GL_ARRAY_BUFFER, roomVBO);
    glBufferData(GL_ARRAY_BUFFER, roomVerts.size() * sizeof(float), roomVerts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); // pos
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(0 * sizeof(float)));
    glEnableVertexAttribArray(1); // uv
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2); // faceId
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(5 * sizeof(float)));
    glBindVertexArray(0);

    // Edge ribbons along the room's structural seams. The back wall is fully
    // framed (top, bottom, left, right) so it reads as a real recessed
    // rectangle behind the figure, and four receding corner seams connect it
    // to the camera-facing opening. The fragment shader breaks each seam up
    // with low-frequency intensity dropouts ("ink running thin"), so even on
    // input images whose silhouette is wide enough to graze the back wall
    // verticals, the lines fade and reappear instead of running as a hard
    // bar across the figure.
    //
    // Each seam is built as a screen-space-thickened triangle-strip ribbon
    // (6 verts = 2 tris per edge), not GL_LINES. Per-vertex we pass the
    // edge's two endpoints A and B in world space, a side sign (-1/+1) for
    // ribbon extrusion, and a parametric t (0 at A, 1 at B). The vertex
    // shader extrudes the line by a fixed pixel width perpendicular to its
    // screen direction so the line stays soft and consistently weighted at
    // any depth, instead of becoming a single aliased pixel in the distance.
    glm::vec3 corners[8] = {
        {-hw,-hh,zBack}, { hw,-hh,zBack}, { hw, hh,zBack}, {-hw, hh,zBack}, // back
        {-hw,-hh,zFront},{ hw,-hh,zFront},{ hw, hh,zFront},{-hw, hh,zFront}  // front
    };
    int edges[][2] = {
        {0,1},          // back wall bottom (behind the base)
        {2,3},          // back wall top (above the head)
        {0,3},          // back wall left vertical (back-left seam)
        {1,2},          // back wall right vertical (back-right seam)
        {0,4},{1,5},{2,6},{3,7} // receding corner seams (back -> front)
    };
    std::vector<float> edgeVerts;
    edgeVerts.reserve(6 * 6 * 8);
    auto pushRibbonVert = [&](glm::vec3 A, glm::vec3 B, float side, float t) {
        edgeVerts.push_back(A.x); edgeVerts.push_back(A.y); edgeVerts.push_back(A.z);
        edgeVerts.push_back(B.x); edgeVerts.push_back(B.y); edgeVerts.push_back(B.z);
        edgeVerts.push_back(side);
        edgeVerts.push_back(t);
    };
    for (auto& e : edges) {
        glm::vec3 A = corners[e[0]];
        glm::vec3 B = corners[e[1]];
        // Two triangles spanning the ribbon. Winding is irrelevant since we
        // don't enable face culling for the room pass.
        pushRibbonVert(A, B, -1.0f, 0.0f);
        pushRibbonVert(A, B, +1.0f, 0.0f);
        pushRibbonVert(A, B, +1.0f, 1.0f);
        pushRibbonVert(A, B, -1.0f, 0.0f);
        pushRibbonVert(A, B, +1.0f, 1.0f);
        pushRibbonVert(A, B, -1.0f, 1.0f);
    }
    edgeVertexCount = (int)(edgeVerts.size() / 8);

    glGenVertexArrays(1, &edgeVAO);
    glGenBuffers(1, &edgeVBO);
    glBindVertexArray(edgeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, edgeVBO);
    glBufferData(GL_ARRAY_BUFFER, edgeVerts.size() * sizeof(float), edgeVerts.data(), GL_STATIC_DRAW);
    const GLsizei eStride = 8 * sizeof(float);
    glEnableVertexAttribArray(0); // endpoint A
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, eStride, (void*)(0 * sizeof(float)));
    glEnableVertexAttribArray(1); // endpoint B
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, eStride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2); // side (-1 / +1)
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, eStride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(3); // parametric t (0 / 1)
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, eStride, (void*)(7 * sizeof(float)));
    glBindVertexArray(0);

    roomShader = Shader("shaders/room.vert", "shaders/room.frag");
    edgeShader = Shader("shaders/box.vert", "shaders/box.frag");
    brightShader = Shader("shaders/fullscreen.vert", "shaders/bloom_bright.frag");
    blurShader = Shader("shaders/fullscreen.vert", "shaders/blur.frag");
    compositeShader = Shader("shaders/fullscreen.vert", "shaders/composite.frag");
    debugRawShader = Shader("shaders/fullscreen.vert", "shaders/debug_raw.frag");
}

void Renderer::destroy() {
    glDeleteFramebuffers(1, &sceneFBO);
    glDeleteTextures(1, &sceneTex);
    glDeleteRenderbuffers(1, &sceneDepth);
    for (int i = 0; i < 2; i++) {
        glDeleteFramebuffers(1, &bloomFBO[i]);
        glDeleteTextures(1, &bloomTex[i]);
    }
    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteVertexArrays(1, &roomVAO);
    glDeleteBuffers(1, &roomVBO);
    glDeleteVertexArrays(1, &edgeVAO);
    glDeleteBuffers(1, &edgeVBO);
}

void Renderer::resize(int screenWidth, int screenHeight) {
    screenW = screenWidth;
    screenH = screenHeight;
    createSceneTargets();
    createBloomTargets();
}

glm::mat4 Renderer::computeViewProj() const {
    float aspect = (float)screenW / (float)screenH;
    glm::mat4 proj = glm::perspective(glm::radians(50.0f), aspect, 0.05f, 20.0f);
    glm::vec3 eye(0.0f, boxHeight * 0.18f, boxDepth * 1.35f);
    glm::vec3 center(0.0f, -boxHeight * 0.05f, -boxDepth * 0.1f);
    glm::mat4 view = glm::lookAt(eye, center, glm::vec3(0.0f, 1.0f, 0.0f));
    return proj * view;
}

void Renderer::renderQuad() {
    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

void Renderer::beginScene() {
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
    glViewport(0, 0, screenW, screenH);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::drawRoom(const glm::mat4& viewProj, float time) {
    float zBack = -boxDepth * 0.6f;
    float zFront = boxDepth * 0.4f;

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    roomShader.use();
    roomShader.setMat4("uViewProj", viewProj);
    roomShader.setFloat("uZBack", zBack);
    roomShader.setFloat("uZFront", zFront);
    roomShader.setFloat("uTime", time);
    glBindVertexArray(roomVAO);
    glDrawArrays(GL_TRIANGLES, 0, roomVertexCount);
    glBindVertexArray(0);

    // Edge ribbons over the shaded walls. They sit exactly on the wall seams,
    // so with normal depth testing they z-fight the walls and vanish; draw
    // them with depth test off (over the just-drawn walls, before particles)
    // and additive blending so they read as lit seams. The vertex shader
    // extrudes each seam into a soft, pixel-wide ribbon and the fragment
    // shader feathers it with a Gaussian cross-section, so the lines bloom
    // naturally instead of looking like aliased GL_LINES rasterizations.
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    edgeShader.use();
    edgeShader.setMat4("uViewProj", viewProj);
    edgeShader.setVec3("uColor", glm::vec3(0.42f, 0.40f, 0.34f));
    edgeShader.setVec2("uScreenSize", glm::vec2((float)screenW, (float)screenH));
    edgeShader.setFloat("uHalfWidthPx", 1.7f);
    edgeShader.setFloat("uZBack", zBack);
    edgeShader.setFloat("uZFront", zFront);
    edgeShader.setFloat("uTime", time);
    glBindVertexArray(edgeVAO);
    glDrawArrays(GL_TRIANGLES, 0, edgeVertexCount);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::compositeRaw() {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenW, screenH);
    debugRawShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTex);
    debugRawShader.setInt("uScene", 0);
    renderQuad();
}

void Renderer::composite(float time) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    // Bright-pass extract into bloomFBO[0] at half resolution.
    glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO[0]);
    glViewport(0, 0, bloomW, bloomH);
    brightShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTex);
    brightShader.setInt("uScene", 0);
    brightShader.setFloat("uThreshold", bloomThreshold);
    renderQuad();

    // Ping-pong blur (horizontal/vertical x N passes).
    glm::vec2 texel(1.0f / bloomW, 1.0f / bloomH);
    blurShader.use();
    blurShader.setVec2("uTexelSize", texel);
    int src = 0, dst = 1;
    const int blurPasses = 4;
    for (int i = 0; i < blurPasses; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO[dst]);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, bloomTex[src]);
        blurShader.setInt("uTex", 0);
        blurShader.setVec2("uDirection", (i % 2 == 0) ? glm::vec2(1, 0) : glm::vec2(0, 1));
        renderQuad();
        std::swap(src, dst);
    }

    // Composite scene + bloom to the default framebuffer.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenW, screenH);
    compositeShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTex);
    compositeShader.setInt("uScene", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomTex[src]);
    compositeShader.setInt("uBloom", 1);
    compositeShader.setFloat("uBloomStrength", bloomStrength);
    compositeShader.setFloat("uExposure", exposure);
    compositeShader.setFloat("uTime", time);
    renderQuad();
}
