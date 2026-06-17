// ShaderLoader.cpp
#include "ShaderLoader.h"
#include "glfuncs.h"
#include <iostream>
#include <cstdio>

// DEBUG: file-based error tracking
static FILE* g_sldbg = nullptr;
static bool g_sldbg_en = true;
static void sldbg_init() { if (!g_sldbg && g_sldbg_en) g_sldbg = fopen("glconv_debug.log", "a"); }
#define SLDBG(fmt, ...) do { sldbg_init(); if (g_sldbg) fprintf(g_sldbg, "  [SL] " fmt "\n", ##__VA_ARGS__); } while(0)
#define SL_ERR(step) do { GLenum _e = glGetError(); if (_e != GL_NO_ERROR) SLDBG("%s err=0x%X", step, _e); } while(0)

ShaderLoader::ShaderLoader(const std::string& vertexCode, const std::string& fragmentCode) {
    linked = false;

    // Compile shaders
    SLDBG("compileShader VERTEX start");
    unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexCode);
    SL_ERR("after compileShader(VERTEX)");
    SLDBG("compileShader FRAGMENT start");
    unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentCode);
    SL_ERR("after compileShader(FRAGMENT)");

    // Link shaders into a program
    programID = glCreateProgram();
    SL_ERR("after glCreateProgram");
    SLDBG("programID=%u vsh=%u fsh=%u", programID, vertexShader, fragmentShader);
    glAttachShader(programID, vertexShader);
    SL_ERR("after glAttachShader(V)");
    glAttachShader(programID, fragmentShader);
    SL_ERR("after glAttachShader(F)");
    // Core Profile: explicitly bind fragment output before linking
    if (glBindFragDataLocation)
        glBindFragDataLocation(programID, 0, "frag_col");
    SL_ERR("after glBindFragDataLocation");
    glLinkProgram(programID);
    SL_ERR("after glLinkProgram");

    // Check linking errors
    int success;
    char infoLog[512];
    glGetProgramiv(programID, GL_LINK_STATUS, &success);
    SL_ERR("after glGetProgramiv(LINK_STATUS)");
    SLDBG("link status=%d", success);
    if (!success) {
        glGetProgramInfoLog(programID, 512, NULL, infoLog);
        SLDBG("link FAILED: %s", infoLog);
        std::cerr << "ERROR::SHADER::PROGRAM::LINKING_FAILED\n" << infoLog << std::endl;
    } else {
        linked = true;
    }

    // Delete shader objects after linking (they are no longer needed)
    glDeleteShader(vertexShader);
    SL_ERR("after glDeleteShader(V)");
    glDeleteShader(fragmentShader);
    SL_ERR("after glDeleteShader(F)");
    SLDBG("constructor done, linked=%d", linked);
}

bool ShaderLoader::isValid() const {
    return linked;
}
ShaderLoader::~ShaderLoader() {
    glDeleteProgram(programID);
}

void ShaderLoader::use() const {
    glUseProgram(programID);
}

void ShaderLoader::setInt(const std::string& name, int value) const {
    glUniform1i(getUniformLocation(name), value);
}

void ShaderLoader::setFloat(const std::string& name, float value) const {
    glUniform1f(getUniformLocation(name), value);
}

void ShaderLoader::setVec2(const std::string& name, float x, float y) const {
    glUniform2f(getUniformLocation(name), x, y);
}

void ShaderLoader::setVec3(const std::string& name, float x, float y, float z) const {
    glUniform3f(getUniformLocation(name), x, y, z);
}

void ShaderLoader::setMat4(const std::string& name, const float* value) const {
    glUniformMatrix4fv(getUniformLocation(name), 1, GL_FALSE, value);
}

unsigned int ShaderLoader::compileShader(unsigned int type, const std::string& source) const {
    unsigned int shader = glCreateShader(type);
    SL_ERR("glCreateShader");
    SLDBG("shader handle=%u type=0x%X", shader, type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    SL_ERR("glShaderSource");
    glCompileShader(shader);
    SL_ERR("glCompileShader");

    int success;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    SL_ERR("glGetShaderiv(COMPILE_STATUS)");
    SLDBG("compile status=%d", success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        SLDBG("compile FAILED: %s", infoLog);
        std::string shaderType = (type == GL_VERTEX_SHADER) ? "VERTEX" : "FRAGMENT";
        std::cerr << "ERROR::SHADER::" << shaderType << "::COMPILATION_FAILED\n" << infoLog << std::endl;
    }
    return shader;
}

unsigned int ShaderLoader::getUniformLocation(const std::string& name) const {
    if (uniformLocationCache.find(name) != uniformLocationCache.end())
        return uniformLocationCache[name];

    int location = glGetUniformLocation(programID, name.c_str());
    if (location == -1)
        std::cerr << "WARNING::UNIFORM::" << name << " not found in shader" << std::endl;
    uniformLocationCache[name] = location;
    return location;
}