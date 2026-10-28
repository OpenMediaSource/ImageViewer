#ifndef FORMAT_CONV_H
#define FORMAT_CONV_H

#include "glrender.h"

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
    bool GenerateQuad();

    GlFramebuffer fbo_;
    GlFullscreenQuad quad_;

    // Input textures
    std::vector<GlTexture> textures_;
};

#endif // FORMAT_CONV_H
