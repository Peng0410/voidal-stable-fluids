#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include "Shader.h"

// Minimal on-screen text overlay (controls reminder, status messages) using
// stb_easy_font's vector glyphs, rendered as 2D triangles in screen space.
class HUD {
public:
    void init();
    void destroy();

    // Draws `text` with its top-left corner at (x, y) in screen pixels
    // (origin top-left), at the given pixel scale.
    void render(const std::string& text, float x, float y, float scale,
                 const glm::vec3& color, int screenW, int screenH);

private:
    GLuint vao = 0, vbo = 0;
    Shader shader;
};
