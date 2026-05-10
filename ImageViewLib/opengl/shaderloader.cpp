// ShaderLoader.cpp
#include "ShaderLoader.h"
#include <fstream>
#include <sstream>
#include <iostream>

ShaderLoader::ShaderLoader(const std::string vertexCode, const std::string fragmentCode) {
    // Compile shaders
    unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexCode);
    unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentCode);

    // Link shaders into a program
    programID = glCreateProgram();
    glAttachShader(programID, vertexShader);
    glAttachShader(programID, fragmentShader);
    glLinkProgram(programID);

    // Check linking errors
    int success;
    char infoLog[512];
    glGetProgramiv(programID, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(programID, 512, NULL, infoLog);
        std::cerr << "ERROR::SHADER::PROGRAM::LINKING_FAILED\n" << infoLog << std::endl;
    }

    // Delete shader objects after linking (they are no longer needed)
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
}
ShaderLoader::ShaderLoader(const std::string& vertexPath, const std::string& fragmentPath) {
    // 1. Read shader source code from files
    std::string vertexCode = readFile(vertexPath);
    std::string fragmentCode = readFile(fragmentPath);
    ShaderLoader::ShaderLoader(vertexCode,fragmentCode);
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

std::string ShaderLoader::readFile(const std::string& filepath) const {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "ERROR::SHADER::FILE_NOT_FOUND: " << filepath << std::endl;
        return "";
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

unsigned int ShaderLoader::compileShader(unsigned int type, const std::string& source) const {
    unsigned int shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    int success;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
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