#include "HUD.h"

#define STB_EASY_FONT_IMPLEMENTATION
#include "stb_easy_font.h"

#include <vector>

namespace {
struct Vertex {
    float x, y, z;
    unsigned char color[4];
};
}

void HUD::init() {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)(3 * sizeof(float)));

    glBindVertexArray(0);

    shader = Shader("shaders/hud.vert", "shaders/hud.frag");
}

void HUD::destroy() {
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
}

void HUD::render(const std::string& text, float x, float y, float scale,
                  const glm::vec3& color, int screenW, int screenH) {
    unsigned char col[4] = {
        (unsigned char)(color.r * 255.0f),
        (unsigned char)(color.g * 255.0f),
        (unsigned char)(color.b * 255.0f),
        255
    };

    // Each quad is 4 vertices * 16 bytes; this buffer comfortably fits a
    // multi-line HUD message.
    static char raw[64 * 1024];
    int numQuads = stb_easy_font_print(0, 0, const_cast<char*>(text.c_str()), col, raw, sizeof(raw));

    Vertex* quadVerts = reinterpret_cast<Vertex*>(raw);
    std::vector<Vertex> tris;
    tris.reserve(numQuads * 6);
    for (int i = 0; i < numQuads; i++) {
        Vertex* q = quadVerts + i * 4;
        for (int j = 0; j < 4; j++) {
            q[j].x = q[j].x * scale + x;
            q[j].y = q[j].y * scale + y;
        }
        tris.push_back(q[0]); tris.push_back(q[1]); tris.push_back(q[2]);
        tris.push_back(q[0]); tris.push_back(q[2]); tris.push_back(q[3]);
    }
    if (tris.empty()) return;

    shader.use();
    shader.setVec2("uScreenSize", glm::vec2((float)screenW, (float)screenH));

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, tris.size() * sizeof(Vertex), tris.data(), GL_DYNAMIC_DRAW);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)tris.size());
    glBindVertexArray(0);
}
