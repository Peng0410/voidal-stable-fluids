#include "Shader.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>

static std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to open shader file: " << path << std::endl;
        return "";
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

GLuint Shader::compile(GLenum type, const std::string& path) {
    std::string src = readFile(path);
    const char* csrc = src.c_str();
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &csrc, nullptr);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char log[1024];
        glGetShaderInfoLog(shader, 1024, nullptr, log);
        std::cerr << "Shader compile error (" << path << "):\n" << log << std::endl;
    }
    return shader;
}

Shader::Shader(const std::string& vertPath, const std::string& fragPath,
               const std::vector<std::string>& tfVaryings) {
    GLuint vs = compile(GL_VERTEX_SHADER, vertPath);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragPath);

    program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);

    if (!tfVaryings.empty()) {
        std::vector<const char*> names;
        for (auto& n : tfVaryings) names.push_back(n.c_str());
        glTransformFeedbackVaryings(program, (GLsizei)names.size(), names.data(), GL_INTERLEAVED_ATTRIBS);
    }

    glLinkProgram(program);

    GLint success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        char log[1024];
        glGetProgramInfoLog(program, 1024, nullptr, log);
        std::cerr << "Program link error (" << vertPath << ", " << fragPath << "):\n" << log << std::endl;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
}

Shader::~Shader() {
    if (program) glDeleteProgram(program);
}

Shader::Shader(Shader&& other) noexcept : program(other.program) {
    other.program = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        if (program) glDeleteProgram(program);
        program = other.program;
        other.program = 0;
    }
    return *this;
}

void Shader::use() const {
    glUseProgram(program);
}

void Shader::setInt(const std::string& name, int value) const {
    glUniform1i(glGetUniformLocation(program, name.c_str()), value);
}

void Shader::setFloat(const std::string& name, float value) const {
    glUniform1f(glGetUniformLocation(program, name.c_str()), value);
}

void Shader::setVec2(const std::string& name, const glm::vec2& v) const {
    glUniform2fv(glGetUniformLocation(program, name.c_str()), 1, &v[0]);
}

void Shader::setVec3(const std::string& name, const glm::vec3& v) const {
    glUniform3fv(glGetUniformLocation(program, name.c_str()), 1, &v[0]);
}

void Shader::setVec4(const std::string& name, const glm::vec4& v) const {
    glUniform4fv(glGetUniformLocation(program, name.c_str()), 1, &v[0]);
}

void Shader::setMat4(const std::string& name, const glm::mat4& m) const {
    glUniformMatrix4fv(glGetUniformLocation(program, name.c_str()), 1, GL_FALSE, &m[0][0]);
}
