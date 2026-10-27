// ShaderLoader.cpp
#include "shaderloader.h"
#include "gl_debug.h"
#include <glad/glad.h>

#define SL_ERR(step) do { GLenum _e = glGetError(); if (_e != GL_NO_ERROR) GlLog("  [SL] %s err=0x%X\n", step, _e); } while(0)

ShaderLoader::ShaderLoader(const std::string& vertexCode, const std::string& fragmentCode) {
    linked_ = false;

    // Compile shaders
    GlLog("  [SL] CompileShader VERTEX start\n");
    unsigned int vertexShader = CompileShader(GL_VERTEX_SHADER, vertexCode);
    SL_ERR("after CompileShader(VERTEX)");
    GlLog("  [SL] CompileShader FRAGMENT start\n");
    unsigned int fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentCode);
    SL_ERR("after CompileShader(FRAGMENT)");

    // Link shaders into a program
    programID_ = glCreateProgram();
    SL_ERR("after glCreateProgram");
    GlLog("  [SL] programID_=%u vsh=%u fsh=%u\n", programID_, vertexShader, fragmentShader);
    glAttachShader(programID_, vertexShader);
    SL_ERR("after glAttachShader(V)");
    glAttachShader(programID_, fragmentShader);
    SL_ERR("after glAttachShader(F)");
    // Core Profile: explicitly bind fragment output before linking
    if (glBindFragDataLocation)
        glBindFragDataLocation(programID_, 0, "frag_col");
    SL_ERR("after glBindFragDataLocation");
    glLinkProgram(programID_);
    SL_ERR("after glLinkProgram");

    // Check linking errors
    int success;
    char infoLog[512];
    glGetProgramiv(programID_, GL_LINK_STATUS, &success);
    SL_ERR("after glGetProgramiv(LINK_STATUS)");
    GlLog("  [SL] link status=%d\n", success);
    if (!success) {
        glGetProgramInfoLog(programID_, 512, NULL, infoLog);
        GlLog("  [SL] link FAILED: %s\n", infoLog);
        GlLog("ERROR::SHADER::PROGRAM::LINKING_FAILED\n%s\n", infoLog);
    } else {
        linked_ = true;
    }

    // Delete shader objects after linking (they are no longer needed)
    glDeleteShader(vertexShader);
    SL_ERR("after glDeleteShader(V)");
    glDeleteShader(fragmentShader);
    SL_ERR("after glDeleteShader(F)");
    GlLog("  [SL] constructor done, linked_=%d\n", linked_);
}

bool ShaderLoader::IsValid() const {
    return linked_;
}
ShaderLoader::~ShaderLoader() {
    glDeleteProgram(programID_);
}

void ShaderLoader::Use() const {
    glUseProgram(programID_);
}

void ShaderLoader::SetInt(const std::string& name, int value) const {
    glUniform1i(GetUniformLocation(name), value);
}

void ShaderLoader::SetFloat(const std::string& name, float value) const {
    glUniform1f(GetUniformLocation(name), value);
}

void ShaderLoader::SetVec2(const std::string& name, float x, float y) const {
    glUniform2f(GetUniformLocation(name), x, y);
}

void ShaderLoader::SetVec3(const std::string& name, float x, float y, float z) const {
    glUniform3f(GetUniformLocation(name), x, y, z);
}

void ShaderLoader::SetMat4(const std::string& name, const float* value) const {
    glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, value);
}

unsigned int ShaderLoader::CompileShader(unsigned int type, const std::string& source) const {
    unsigned int shader = glCreateShader(type);
    SL_ERR("glCreateShader");
    GlLog("  [SL] shader handle=%u type=0x%X\n", shader, type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    SL_ERR("glShaderSource");
    glCompileShader(shader);
    SL_ERR("glCompileShader");

    int success;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    SL_ERR("glGetShaderiv(COMPILE_STATUS)");
    GlLog("  [SL] compile status=%d\n", success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        GlLog("  [SL] compile FAILED: %s\n", infoLog);
        std::string shaderType = (type == GL_VERTEX_SHADER) ? "VERTEX" : "FRAGMENT";
        GlLog("ERROR::SHADER::%s::COMPILATION_FAILED\n%s\n",
               shaderType.c_str(), infoLog);
    }
    return shader;
}

unsigned int ShaderLoader::GetUniformLocation(const std::string& name) const {
    if (uniformLocationCache_.find(name) != uniformLocationCache_.end())
        return uniformLocationCache_[name];

    int location = glGetUniformLocation(programID_, name.c_str());
    if (location == -1)
        GlLog("WARNING::UNIFORM::%s not found in shader\n", name.c_str());
    uniformLocationCache_[name] = location;
    return location;
}