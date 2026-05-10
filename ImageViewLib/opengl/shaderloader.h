#ifndef SHADER_LOADER_H
#define SHADER_LOADER_H

#include <string>
#include <unordered_map>

class ShaderLoader {
public:
    // Constructor: reads and compiles vertex and fragment shaders from file paths
    ShaderLoader(const std::string vertexPath, const std::string fragmentPath);
    ShaderLoader(const std::string vertexCode, const std::string fragmentCode);
    // Destructor: deletes the shader program
    ~ShaderLoader();

    // Activate the shader program
    void use() const;

    // Utility methods to set uniform values
    void setInt(const std::string& name, int value) const;
    void setFloat(const std::string& name, float value) const;
    void setVec2(const std::string& name, float x, float y) const;
    void setVec3(const std::string& name, float x, float y, float z) const;
    void setMat4(const std::string& name, const float* value) const;

private:
    unsigned int programID;
    std::unordered_map<std::string, unsigned int> uniformLocationCache;

    // Helper to read a file into a string
    std::string readFile(const std::string& filepath) const;

    // Helper to compile a shader from source code
    unsigned int compileShader(unsigned int type, const std::string& source) const;

    // Helper to get the location of a uniform (cached)
    unsigned int getUniformLocation(const std::string& name) const;
};

#endif // SHADER_LOADER_H
