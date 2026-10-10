#ifndef FORMAT_CONV_H
#define FORMAT_CONV_H

#include <vector>

/**
 * @brief GPU-accelerated pixel format converter using OpenGL fragment shaders.
 *
 * Accepts raw pixel data in any supported ImgFormat, uploads it as one or more
 * OpenGL textures_, renders a full-screen quad with the appropriate conversion
 * fragment shader, and reads back RGBA result pixels.
 *
 * Uses GLAD for OpenGL function loading and GLFW for headless context.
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
    bool Convert(unsigned char* data, int format, int width, int height, unsigned char* out_rgba);

private:
    // Texture upload helpers
    unsigned int UploadTexture8(const void* data, int w, int h, int channels);
    unsigned int UploadTexture16(const void* data, int w, int h, int channels);
    unsigned int UploadTextureUI8(const void* data, int w, int h, int channels);
    unsigned int UploadTextureUI16(const void* data, int w, int h, int channels);

    void DeleteTextures();
    bool GenerateFBO(int width, int height);
    void GenerateQuad();

    // GL objects
    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;
    unsigned int ebo_ = 0;
    unsigned int fbo_ = 0;
    unsigned int fboTexture_ = 0;
    int fboWidth_ = 0;
    int fboHeight_ = 0;

    // Input textures_
    std::vector<unsigned int> textures_;
};

#endif // FORMAT_CONV_H
