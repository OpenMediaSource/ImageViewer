// ShaderLoader.cpp
#include "shaderloader.h"
#include "gl_debug.h"
#include <glad/glad.h>

#include <vector>

#define SL_ERR(step) do { GLenum _e = glGetError(); if (_e != GL_NO_ERROR) GlLog("  [SL] %s err=0x%X\n", step, _e); } while(0)

namespace {

std::string GetProgramInfoLog(unsigned int program)
{
    GLint length = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
    if (length <= 0) {
        return {};
    }
    std::vector<char> buffer(static_cast<size_t>(length));
    GLsizei written = 0;
    glGetProgramInfoLog(program, length, &written, buffer.data());
    return std::string(buffer.data(), static_cast<size_t>(written));
}

std::string GetShaderInfoLog(unsigned int shader)
{
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    if (length <= 0) {
        return {};
    }
    std::vector<char> buffer(static_cast<size_t>(length));
    GLsizei written = 0;
    glGetShaderInfoLog(shader, length, &written, buffer.data());
    return std::string(buffer.data(), static_cast<size_t>(written));
}

} // namespace

ShaderLoader::ShaderLoader(const std::string& vertexCode,
                           const std::string& fragmentCode)
{
    Init(vertexCode, fragmentCode);
}

void ShaderLoader::Init(const std::string& vertexCode,
                        const std::string& fragmentCode)
{
    programID_ = 0;
    linked_ = false;

    GlLog("  [SL] CompileShader VERTEX start\n");
    const unsigned int vertexShader = CompileShader(GL_VERTEX_SHADER, vertexCode);
    SL_ERR("after CompileShader(VERTEX)");
    if (vertexShader == 0) {
        return;
    }

    GlLog("  [SL] CompileShader FRAGMENT start\n");
    const unsigned int fragmentShader =
        CompileShader(GL_FRAGMENT_SHADER, fragmentCode);
    SL_ERR("after CompileShader(FRAGMENT)");
    if (fragmentShader == 0) {
        glDeleteShader(vertexShader);
        return;
    }

    programID_ = glCreateProgram();
    SL_ERR("after glCreateProgram");
    GlLog("  [SL] programID_=%u vsh=%u fsh=%u\n",
          programID_, vertexShader, fragmentShader);
    if (programID_ == 0) {
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return;
    }

    glAttachShader(programID_, vertexShader);
    SL_ERR("after glAttachShader(V)");
    glAttachShader(programID_, fragmentShader);
    SL_ERR("after glAttachShader(F)");
    if (glBindFragDataLocation) {
        glBindFragDataLocation(programID_, 0, "frag_col");
    }
    SL_ERR("after glBindFragDataLocation");
    glLinkProgram(programID_);
    SL_ERR("after glLinkProgram");

    int success = 0;
    glGetProgramiv(programID_, GL_LINK_STATUS, &success);
    SL_ERR("after glGetProgramiv(LINK_STATUS)");
    GlLog("  [SL] link status=%d\n", success);
    if (success) {
        linked_ = true;
    } else {
        const std::string infoLog = GetProgramInfoLog(programID_);
        GlLog("  [SL] link FAILED: %s\n", infoLog.c_str());
        GlLog("ERROR::SHADER::PROGRAM::LINKING_FAILED\n%s\n", infoLog.c_str());
    }

    glDeleteShader(vertexShader);
    SL_ERR("after glDeleteShader(V)");
    glDeleteShader(fragmentShader);
    SL_ERR("after glDeleteShader(F)");

    if (!linked_) {
        glDeleteProgram(programID_);
        programID_ = 0;
    }
    GlLog("  [SL] constructor done, linked_=%d\n", linked_);
}

bool ShaderLoader::IsValid() const
{
    return linked_;
}

ShaderLoader::~ShaderLoader()
{
    if (programID_ != 0) {
        glDeleteProgram(programID_);
    }
}

void ShaderLoader::Use() const
{
    glUseProgram(programID_);
}

void ShaderLoader::SetInt(const std::string& name, int value) const
{
    const int location = GetUniformLocation(name);
    if (location >= 0) {
        glUniform1i(location, value);
    }
}

void ShaderLoader::SetFloat(const std::string& name, float value) const
{
    const int location = GetUniformLocation(name);
    if (location >= 0) {
        glUniform1f(location, value);
    }
}

void ShaderLoader::SetVec2(const std::string& name, float x, float y) const
{
    const int location = GetUniformLocation(name);
    if (location >= 0) {
        glUniform2f(location, x, y);
    }
}

void ShaderLoader::SetVec3(const std::string& name, float x, float y, float z) const
{
    const int location = GetUniformLocation(name);
    if (location >= 0) {
        glUniform3f(location, x, y, z);
    }
}

void ShaderLoader::SetMat4(const std::string& name, const float* value) const
{
    const int location = GetUniformLocation(name);
    if (location >= 0) {
        glUniformMatrix4fv(location, 1, GL_FALSE, value);
    }
}

unsigned int ShaderLoader::CompileShader(unsigned int type,
                                         const std::string& source) const
{
    const unsigned int shader = glCreateShader(type);
    SL_ERR("glCreateShader");
    GlLog("  [SL] shader handle=%u type=0x%X\n", shader, type);
    if (shader == 0) {
        return 0;
    }

    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    SL_ERR("glShaderSource");
    glCompileShader(shader);
    SL_ERR("glCompileShader");

    int success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    SL_ERR("glGetShaderiv(COMPILE_STATUS)");
    GlLog("  [SL] compile status=%d\n", success);
    if (!success) {
        const std::string infoLog = GetShaderInfoLog(shader);
        GlLog("  [SL] compile FAILED: %s\n", infoLog.c_str());
        const std::string shaderType =
            (type == GL_VERTEX_SHADER) ? "VERTEX" : "FRAGMENT";
        GlLog("ERROR::SHADER::%s::COMPILATION_FAILED\n%s\n",
              shaderType.c_str(), infoLog.c_str());
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

int ShaderLoader::GetUniformLocation(const std::string& name) const
{
    const auto cached = uniformLocationCache_.find(name);
    if (cached != uniformLocationCache_.end()) {
        return cached->second;
    }

    const int location = glGetUniformLocation(programID_, name.c_str());
    if (location < 0) {
        GlLog("WARNING::UNIFORM::%s not found in shader\n", name.c_str());
    }
    uniformLocationCache_[name] = location;
    return location;
}
