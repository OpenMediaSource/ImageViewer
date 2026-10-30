#ifndef SHADER_LOADER_H

// INTERNAL: library-internal, not part of the public API.
#define SHADER_LOADER_H

#include <string>
#include <unordered_map>

class ShaderLoader {
public:
    // Constructor: compiles vertex and fragment shaders from source strings
    ShaderLoader(const std::string& vertexCode, const std::string& fragmentCode);
    // Destructor: deletes the shader program
    ~ShaderLoader();

    ShaderLoader(const ShaderLoader&) = delete;
    ShaderLoader& operator=(const ShaderLoader&) = delete;

    // Activate the shader program
    void Use() const;

    // Check if the shader program linked_ successfully
    bool IsValid() const;

    // Get the OpenGL program handle
    unsigned int GetProgramID() const { return programID_; }

    // Utility methods to set uniform values
    void SetInt(const std::string& name, int value) const;
    void SetFloat(const std::string& name, float value) const;
    void SetVec2(const std::string& name, float x, float y) const;
    void SetVec3(const std::string& name, float x, float y, float z) const;
    void SetMat4(const std::string& name, const float* value) const;

private:
    unsigned int programID_ = 0;
    bool linked_ = false;
    mutable std::unordered_map<std::string, int> uniformLocationCache_;

    // Shared initialization: compile and link vertex + fragment shader source
    void Init(const std::string& vertexCode, const std::string& fragmentCode);

    // Helper to compile a shader from source code
    unsigned int CompileShader(unsigned int type, const std::string& source) const;

    // Helper to get the location of a uniform (cached)
    int GetUniformLocation(const std::string& name) const;
};

#endif // SHADER_LOADER_H
