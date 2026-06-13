#ifndef FORMAT_CONV_H
#define FORMAT_CONV_H

#include <vector>

/**
 * @brief GPU-accelerated pixel format converter using OpenGL fragment shaders.
 *
 * Accepts raw pixel data in any supported ImgFormat, uploads it as one or more
 * OpenGL textures, renders a full-screen quad with the appropriate conversion
 * fragment shader, and reads back RGBA result pixels.
 *
 * Uses dynamic OpenGL function pointer loading (glfuncs.h) — no GLAD/GLFW headers needed.
 */
class GLFormatConverter {
public:
    GLFormatConverter();
    ~GLFormatConverter();

    /**
     * @brief Perform GPU format conversion.
     * @param data      Raw pixel data pointer.
     * @param format    ImgFormat enum value.
     * @param width     Image width in pixels.
     * @param height    Image height in pixels.
     * @param out_rgba  Output buffer (must be width*height*4 bytes).
     * @return true on success.
     */
    bool convert(unsigned char* data, int format, int width, int height, unsigned char* out_rgba);

private:
    // Texture upload helpers
    unsigned int uploadTexture8(const void* data, int w, int h, int channels);
    unsigned int uploadTexture16(const void* data, int w, int h, int channels);
    unsigned int uploadTextureUI8(const void* data, int w, int h, int channels);
    unsigned int uploadTextureUI16(const void* data, int w, int h, int channels);

    void deleteTextures();
    bool ensureFBO(int width, int height);
    void renderQuad();

    // GL objects
    unsigned int VAO = 0;
    unsigned int VBO = 0;
    unsigned int EBO = 0;
    unsigned int fbo = 0;
    unsigned int fboTexture = 0;
    unsigned int rbo = 0;
    int fboWidth = 0;
    int fboHeight = 0;

    // Input textures
    std::vector<unsigned int> textures;
};

#endif // FORMAT_CONV_H
