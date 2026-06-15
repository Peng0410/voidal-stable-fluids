#pragma once
#include <glad/gl.h>
#include <string>
#include <vector>
#include <glm/glm.hpp>

// Compiles and links a GLSL program from vertex + fragment source files.
// Optionally accepts transform-feedback output varyings (for particle update programs).
class Shader {
public:
    Shader() = default;
    Shader(const std::string& vertPath, const std::string& fragPath,
           const std::vector<std::string>& tfVaryings = {});
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    void use() const;
    GLuint id() const { return program; }

    void setInt(const std::string& name, int value) const;
    void setFloat(const std::string& name, float value) const;
    void setVec2(const std::string& name, const glm::vec2& v) const;
    void setVec3(const std::string& name, const glm::vec3& v) const;
    void setVec4(const std::string& name, const glm::vec4& v) const;
    void setMat4(const std::string& name, const glm::mat4& m) const;

private:
    GLuint program = 0;
    static GLuint compile(GLenum type, const std::string& path);
};
