#ifndef SHADER_LOADER_H
#define SHADER_LOADER_H

#include <string>
#include <unordered_map>

class ShaderLoader {
public:
    // Constructor: compiles vertex and fragment shaders from source strings
    ShaderLoader(const std::string& vertexCode, const std::string& fragmentCode);
    // Destructor: deletes the shader program
    ~ShaderLoader();

    // Activate the shader program
    void use() const;

    // Check if the shader program linked successfully
    bool isValid() const;

    // Get the OpenGL program handle
    unsigned int getProgramID() const { return programID; }

    // Utility methods to set uniform values
    void setInt(const std::string& name, int value) const;
    void setFloat(const std::string& name, float value) const;
    void setVec2(const std::string& name, float x, float y) const;
    void setVec3(const std::string& name, float x, float y, float z) const;
    void setMat4(const std::string& name, const float* value) const;

private:
    unsigned int programID;
    bool linked;
    mutable std::unordered_map<std::string, unsigned int> uniformLocationCache;

    // Shared initialization: compile and link vertex + fragment shader source
    void init(const std::string& vertexCode, const std::string& fragmentCode);

    // Helper to compile a shader from source code
    unsigned int compileShader(unsigned int type, const std::string& source) const;

    // Helper to get the location of a uniform (cached)
    unsigned int getUniformLocation(const std::string& name) const;
};

#endif // SHADER_LOADER_H
