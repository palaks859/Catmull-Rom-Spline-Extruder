#include "render/Shader.hpp"

#include <glm/gtc/type_ptr.hpp>
#include <vector>

namespace render {

namespace {

GLuint compileStage(GLenum type, const char* source, std::string& outError) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == GL_FALSE) {
        GLint logLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> log(static_cast<std::size_t>(logLen > 1 ? logLen : 1));
        glGetShaderInfoLog(shader, logLen, nullptr, log.data());
        outError = std::string(type == GL_VERTEX_SHADER ? "Vertex" : "Fragment") +
                   " shader compile error:\n" + log.data();
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

}  // namespace

Shader::~Shader() {
    destroy();
}

Shader::Shader(Shader&& other) noexcept : programId_(other.programId_) {
    other.programId_ = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        destroy();
        programId_ = other.programId_;
        other.programId_ = 0;
    }
    return *this;
}

void Shader::destroy() {
    if (programId_ != 0) {
        glDeleteProgram(programId_);
        programId_ = 0;
    }
}

bool Shader::compileFromSource(
    const char* vertexSrc,
    const char* fragmentSrc,
    std::string& outError) {
    destroy();

    GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSrc, outError);
    if (vs == 0) {
        return false;
    }

    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSrc, outError);
    if (fs == 0) {
        glDeleteShader(vs);
        return false;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE) {
        GLint logLen = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> log(static_cast<std::size_t>(logLen > 1 ? logLen : 1));
        glGetProgramInfoLog(program, logLen, nullptr, log.data());
        outError = std::string("Shader program link error:\n") + log.data();
        glDeleteProgram(program);
        return false;
    }

    programId_ = program;
    outError.clear();
    return true;
}

void Shader::use() const {
    glUseProgram(programId_);
}

void Shader::setInt(const char* name, int value) const {
    glUniform1i(glGetUniformLocation(programId_, name), value);
}

void Shader::setFloat(const char* name, float value) const {
    glUniform1f(glGetUniformLocation(programId_, name), value);
}

void Shader::setVec2(const char* name, const glm::vec2& value) const {
    glUniform2f(glGetUniformLocation(programId_, name), value.x, value.y);
}

void Shader::setVec4(const char* name, const glm::vec4& value) const {
    glUniform4f(glGetUniformLocation(programId_, name), value.x, value.y, value.z, value.w);
}

void Shader::setMat4(const char* name, const glm::mat4& value) const {
    glUniformMatrix4fv(glGetUniformLocation(programId_, name), 1, GL_FALSE, glm::value_ptr(value));
}

}  // namespace render
