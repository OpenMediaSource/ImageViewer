#include "formatconv.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include "glfuncs.h"
#include <cassert>
#include <iostream>
#include <vector>

// ============================================================================
// ImgFormat enum values (from imageformat.h)
// ============================================================================
// YUV:  15=YUV, 16=AYUV, 17=444P, 18=YV24, 19=YV32, 20=Y410, 21=Y416
//       22=YUY2, 23=VYUY, 24=YVYU, 25=P208, 30=NV16, 31=NV61, 32=P010, 33=P016
//       34=NV12, 35=NV21, 36=YV12, 37=I420, 38=I010, 39=422V, 40=NV11, 41=411P, 42=411R
// RGB:  44=RGB24, 45=BGR24, 46=RGBA, 47=BGRA, 48=ARGB, 49=ABGR
//       50=RGBX, 51=BGRX, 52=XRGB, 53=XBGR, 54=RGBP, 55=BGRP
//       56=BGR565, 57=RGB565, 58=ARGB64, 59=ABGR64, 60=AR30, 61=AB30
//       62=ARGB4, 63=XRGB4, 64=A1RGB5, 65=X1RGB5
// GRAY: 67=Y16, 68=Y8, 69=Y800
// RAW:  71=RAW8_RGGB, 72=RAW8_GRBG, 73=RAW8_BGGR, 74=RAW8_GBRG

// ============================================================================
// Plane descriptor for multi-texture formats
// ============================================================================
struct PlaneDesc {
    int count;
    struct {
        int offset;      // byte offset in source data
        int width;       // texture width in pixels
        int height;      // texture height in pixels
        int bpp;         // bytes per pixel (1 or 2)
        int channels;    // 1 = single-channel, 2 = dual-channel interleaved
    } planes[4];
};

static PlaneDesc getPlaneDesc(int format, int w, int h) {
    PlaneDesc pd = {};
    switch (format) {
        // --- Two-texture semi-planar (8-bit) ---
    case 34: // NV12
    case 35: // NV21
        pd.count = 2;
        pd.planes[0] = { 0,          w,   h,     1, 1 };
        pd.planes[1] = { w * h,      w / 2,   h / 2, 1, 2 };
        break;
    case 30: // NV16
    case 31: // NV61
    case 25: // P208 (semi-planar 4:2:2, same layout as NV16)
        pd.count = 2;
        pd.planes[0] = { 0,          w,   h,     1, 1 };
        pd.planes[1] = { w * h,      w / 2,   h,     1, 2 };
        break;
    case 40: // NV11
        pd.count = 2;
        pd.planes[0] = { 0,          w,     h,   1, 1 };
        pd.planes[1] = { w * h,      w / 4, h,   1, 2 };
        break;
        // --- Two-texture semi-planar (10/16-bit) ---
        // P010/P016: Y plane w*h*2 bytes; UV interleaved plane has (w/2)*(h/2)
        // pairs, each pair = 2 channels x 2 bytes = 4 bytes -> total w*h bytes.
    case 32: // P010
    case 33: // P016
        pd.count = 2;
        pd.planes[0] = { 0,              w,     h,     2, 1 };
        pd.planes[1] = { w * h * 2,      w / 2, h / 2, 2, 2 };
        break;
        // --- Three-texture planar (8-bit) ---
    case 37: // I420
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w / 2, h / 2,   1, 1 };
        pd.planes[2] = { w * h + w * h / 4,    w / 2, h / 2,   1, 1 };
        break;
    case 36: // YV12
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w / 2, h / 2,   1, 1 }; // V
        pd.planes[2] = { w * h + w * h / 4,    w / 2, h / 2,   1, 1 }; // U
        break;
    case 17: // 444P
    case 18: // YV24
        pd.count = 3;
        pd.planes[0] = { 0,            w,   h,   1, 1 };
        pd.planes[1] = { w * h,        w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,    w,   h,   1, 1 };
        break;
    case 39: // 422V (440 subsampling)
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w,   h / 2,   1, 1 };
        pd.planes[2] = { w * h + w * h / 2,    w,   h / 2,   1, 1 };
        break;
    case 41: // 411P
    case 42: // 411R
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w / 4, h,     1, 1 };
        pd.planes[2] = { w * h + w * h / 4,    w / 4, h,     1, 1 };
        break;
        // --- Three-texture planar (10-bit) ---
    case 38: // I010
        pd.count = 3;
        pd.planes[0] = { 0,                  w,   h,     2, 1 };
        pd.planes[1] = { w * h * 2,          w / 2, h / 2,   2, 1 };
        pd.planes[2] = { w * h * 2 + w * h / 2,  w / 2, h / 2,   2, 1 };
        break;
        // --- Three-texture planar RGB ---
    case 54: // RGBP
        pd.count = 3;
        pd.planes[0] = { 0,            w,   h,   1, 1 };
        pd.planes[1] = { w * h,        w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,    w,   h,   1, 1 };
        break;
    case 55: // BGRP
        pd.count = 3;
        pd.planes[0] = { 0,            w,   h,   1, 1 };
        pd.planes[1] = { w * h,        w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,    w,   h,   1, 1 };
        break;
        // --- Four-texture ---
    case 19: // YV32
        pd.count = 4;
        pd.planes[0] = { 0,                w,   h,   1, 1 };
        pd.planes[1] = { w * h,            w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,        w,   h,   1, 1 };
        pd.planes[3] = { w * h * 3,        w,   h,   1, 1 };
        break;
    default:
        break;
    }
    return pd;
}

// ============================================================================
// Construction / destruction
// ============================================================================

GLFormatConverter::GLFormatConverter()
    : VAO(0), VBO(0), EBO(0), fbo(0), fboTexture(0), rbo(0), fboWidth(0), fboHeight(0) {
}

GLFormatConverter::~GLFormatConverter() {
    deleteTextures();
    if (VAO) glDeleteVertexArrays(1, &VAO);
    if (VBO) glDeleteBuffers(1, &VBO);
    if (EBO) glDeleteBuffers(1, &EBO);
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (fboTexture) glDeleteTextures(1, &fboTexture);
    if (rbo) glDeleteRenderbuffers(1, &rbo);
}

void GLFormatConverter::deleteTextures() {
    for (auto t : textures) {
        glDeleteTextures(1, &t);
    }
    textures.clear();
}

// ============================================================================
// Texture upload helpers
// ============================================================================

unsigned int GLFormatConverter::uploadTexture8(const void* data, int w, int h, int channels) {
    GLint internalFormat;
    GLenum format;
    switch (channels) {
    case 1: internalFormat = GL_R8;    format = GL_RED; break;
    case 2: internalFormat = GL_RG8;   format = GL_RG;  break;
    case 3: internalFormat = GL_RGB8;  format = GL_RGB; break;
    case 4: internalFormat = GL_RGBA8; format = GL_RGBA; break;
    default: return 0;
    }
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures.push_back(tex);
    return tex;
}

unsigned int GLFormatConverter::uploadTexture16(const void* data, int w, int h, int channels) {
    GLint internalFormat;
    GLenum format;
    switch (channels) {
    case 1: internalFormat = GL_R16;    format = GL_RED; break;
    case 2: internalFormat = GL_RG16;   format = GL_RG;  break;
    case 3: internalFormat = GL_RGB16;  format = GL_RGB; break;
    case 4: internalFormat = GL_RGBA16; format = GL_RGBA; break;
    default: return 0;
    }
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_SHORT, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures.push_back(tex);
    return tex;
}

unsigned int GLFormatConverter::uploadTextureUI8(const void* data, int w, int h, int channels) {
    GLint internalFormat = (channels == 2) ? GL_RG8UI : GL_RGBA8UI;
    GLenum format = (channels == 2) ? GL_RG_INTEGER : GL_RGBA_INTEGER;
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures.push_back(tex);
    return tex;
}

unsigned int GLFormatConverter::uploadTextureUI16(const void* data, int w, int h, int channels) {
    GLint internalFormat = (channels == 2) ? GL_RG16UI : GL_RGBA16UI;
    GLenum format = (channels == 2) ? GL_RG_INTEGER : GL_RGBA_INTEGER;
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_SHORT, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures.push_back(tex);
    return tex;
}

// ============================================================================
// FBO management
// ============================================================================

bool GLFormatConverter::ensureFBO(int width, int height) {
    if (fbo && fboWidth >= width && fboHeight >= height) return true;

    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (fboTexture) glDeleteTextures(1, &fboTexture);
    if (rbo) { glDeleteRenderbuffers(1, &rbo); rbo = 0; }

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    glGenTextures(1, &fboTexture);
    glBindTexture(GL_TEXTURE_2D, fboTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTexture, 0);

    // Color-only FBO: no depth/stencil needed for a full-screen quad pass.

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "GLFormatConverter: FBO not complete" << std::endl;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    fboWidth = width;
    fboHeight = height;
    return true;
}

// ============================================================================
// Full-screen quad rendering
// ============================================================================

void GLFormatConverter::renderQuad() {
    if (!VAO) {
        float vertices[] = {
            -1.0f, -1.0f, 0.0f,  0.0f, 0.0f,
             1.0f, -1.0f, 0.0f,  1.0f, 0.0f,
             1.0f,  1.0f, 0.0f,  1.0f, 1.0f,
            -1.0f,  1.0f, 0.0f,  0.0f, 1.0f,
        };
        unsigned int indices[] = { 0, 1, 2, 0, 2, 3 };
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
}

// ============================================================================
// Shader selection
// ============================================================================

static const char* selectShaderName(int format) {
    switch (format) {
    // --- RGB passthrough (single sampler2D, 'display') ---
    case 44: // RGB24  -> uploaded as GL_RGB8, sample.rgba already correct
    case 46: // RGBA   -> uploaded as GL_RGBA8 (R,G,B,A)
    case 50: // RGBX   -> same as RGBA, ignore X (alpha forced to 1 by shader)
        return conv_rgb24_to_rgba_content;

    // --- RGB channel swizzle (single texture, sampler2D) ---
    case 47: return conv_bgra_to_rgba_content;  // BGRA
    case 48: return conv_argb_to_rgba_content;  // ARGB
    case 49: return conv_abgr_to_rgba_content;  // ABGR
    case 45: return conv_bgr24_to_rgba_content; // BGR24
    case 51: return conv_bgra_to_rgba_content;  // BGRX (BGR + ignored X)
    case 52: return conv_argb_to_rgba_content;  // XRGB
    case 53: return conv_abgr_to_rgba_content;  // XBGR

    // --- Packed RGB (usampler2D) ---
    case 57: return conv_rgb565_to_rgba_content; // RGB565
    case 56: return conv_bgr565_to_rgba_content; // BGR565
    case 64: return conv_a1rgb5_to_rgba_content; // A1RGB5
    case 65: return conv_a1rgb5_to_rgba_content; // X1RGB5
    case 62: return conv_argb4_to_rgba_content;  // ARGB4
    case 63: return conv_argb4_to_rgba_content;  // XRGB4
    case 60: return conv_ar30_to_rgba_content;   // AR30
    case 61: return conv_ab30_to_rgba_content;   // AB30
    case 58: return conv_argb64_to_rgba_content; // ARGB64
    case 59: return conv_abgr64_to_rgba_content; // ABGR64

    // --- Grayscale ---
    case 68:  // Y8
    case 69:  // Y800
        return conv_y8_to_rgba_content;
    case 67: return conv_y16_to_rgba_content;   // Y16

    // --- Packed YUV (single texture) ---
    case 15: return conv_yuv_to_rgba_content;   // YUV
    case 16: return conv_ayuv_to_rgba_content;  // AYUV
    case 22: return conv_yuy2_to_rgba_content;  // YUY2
    case 23: return conv_vyuy_to_rgba_content;  // VYUY
    case 24: return conv_yvyu_to_rgba_content;  // YVYU
    case 20: return conv_y410_to_rgba_content;  // Y410
    case 21: return conv_y416_to_rgba_content;  // Y416

    // --- Multi-texture YUV ---
    case 34: return conv_nv12_to_rgba_content;  // NV12
    case 35: return conv_nv21_to_rgba_content;  // NV21
    case 30: return conv_nv16_to_rgba_content;  // NV16
    case 31: return conv_nv61_to_rgba_content;  // NV61
    case 40: return conv_nv11_to_rgba_content;  // NV11
    case 32: return conv_p010_to_rgba_content;  // P010
    case 33: return conv_p016_to_rgba_content;  // P016
    case 37: return conv_i420_to_rgba_content;  // I420
    case 36: return conv_yv12_to_rgba_content;  // YV12
    case 17: return conv_444p_to_rgba_content;  // 444P
    case 18: return conv_yv24_to_rgba_content;  // YV24
    case 39: return conv_422v_to_rgba_content;  // 422V
    case 41: return conv_411p_to_rgba_content;  // 411P
    case 42: return conv_411r_to_rgba_content;  // 411R
    case 25: return conv_p208_to_rgba_content;  // P208
    case 38: return conv_i010_to_rgba_content;  // I010
    case 54: return conv_rgbp_to_rgba_content;  // RGBP
    case 55: return conv_bgrp_to_rgba_content;  // BGRP
    case 19: return conv_yv32_to_rgba_content;  // YV32

    // --- RAW Bayer ---
    case 71: return conv_raw8_rggb_to_rgba_content; // RAW8_RGGB
    case 72: return conv_raw8_grbg_to_rgba_content; // RAW8_GRBG
    case 73: return conv_raw8_bggr_to_rgba_content; // RAW8_BGGR
    case 74: return conv_raw8_gbrg_to_rgba_content; // RAW8_GBRG

    default:
        return NULL;
    }
}

// ============================================================================
// Main convert entry point
// ============================================================================

bool GLFormatConverter::convert(unsigned char* data, int format, int width, int height, unsigned char* out_rgba) {
    if (!data || !out_rgba || width <= 0 || height <= 0) return false;

    // Save GL state we will modify so we don't surprise the caller.
    GLint prevFBO = 0;
    GLint prevProgram = 0;
    GLint prevVAO = 0;
    GLint prevActiveTex = GL_TEXTURE0;
    GLint prevViewport[4] = {0, 0, 0, 0};
    GLfloat prevClearColor[4] = {0, 0, 0, 0};
    GLint prevUnpackAlign = 4;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFBO);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVAO);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClearColor);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);

    deleteTextures();

    // Determine if this is a multi-texture format
    PlaneDesc pd = getPlaneDesc(format, width, height);

    if (pd.count > 0) {
        // --- Multi-texture path ---
        for (int i = 0; i < pd.count; i++) {
            auto& p = pd.planes[i];
            const void* planeData = data + p.offset;
            if (p.bpp == 1) {
                uploadTexture8(planeData, p.width, p.height, p.channels);
            } else {
                uploadTexture16(planeData, p.width, p.height, p.channels);
            }
        }
    } else {
        // --- Single-texture path ---
        switch (format) {
        case 44: // RGB24
        case 45: // BGR24
            uploadTexture8(data, width, height, 3);
            break;
        case 46: // RGBA
        case 47: // BGRA
        case 48: // ARGB
        case 49: // ABGR
        case 50: // RGBX
        case 51: // BGRX
        case 52: // XRGB
        case 53: // XBGR
        case 15: // YUV
        case 16: // AYUV
            uploadTexture8(data, width, height, 4);
            break;
        case 57: // RGB565
        case 56: // BGR565
        case 64: // A1RGB5
        case 65: // X1RGB5
        case 62: // ARGB4
        case 63: // XRGB4
            uploadTextureUI8(data, width, height, 2);
            break;
        case 60: // AR30
        case 61: // AB30
        case 20: // Y410
            uploadTextureUI8(data, width, height, 4);
            break;
        case 58: // ARGB64
        case 59: // ABGR64
        case 21: // Y416
            uploadTextureUI16(data, width, height, 4);
            break;
        case 22: // YUY2
        case 23: // VYUY
        case 24: // YVYU
            uploadTextureUI8(data, width / 2, height, 4);
            break;
        case 68:  // Y8
        case 69:  // Y800
        case 71:  // RAW8_RGGB
        case 72:  // RAW8_GRBG
        case 73:  // RAW8_BGGR
        case 74:  // RAW8_GBRG
            uploadTexture8(data, width, height, 1);
            break;
        case 67: // Y16
            uploadTexture16(data, width, height, 1);
            break;
        default:
            std::cerr << "GLFormatConverter: unsupported format " << format << std::endl;
            return false;
        }
    }

    // Select shader
    const char* fragShader = selectShaderName(format);
    if (!fragShader) {
        std::cerr << "GLFormatConverter: no shader for format " << format << std::endl;
        return false;
    }

    // Ensure FBO
    if (!ensureFBO(width, height)) return false;

    // Render to FBO
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ShaderLoader shader(process_default_content, fragShader);
    shader.use();

    // Bind textures and set uniforms
    if (pd.count > 0) {
        // Multi-texture: bind each plane to a separate texture unit
        for (int i = 0; i < pd.count && i < (int)textures.size(); i++) {
            glActiveTexture(GL_TEXTURE0 + i);
            glBindTexture(GL_TEXTURE_2D, textures[i]);
        }
        // Set sampler uniforms based on format
        switch (format) {
        case 34: case 35: case 30: case 31: case 40: // NV12/NV21/NV16/NV61/NV11
        case 32: case 33: // P010/P016
        case 25: // P208 (semi-planar 4:2:2)
            shader.setInt("uYtex", 0);
            shader.setInt("uUVtex", 1);
            break;
        case 37: case 17: case 39: // I420/444P/422V
        case 41: case 42: case 38: // 411P/411R/I010
            shader.setInt("uYtex", 0);
            shader.setInt("uUtex", 1);
            shader.setInt("uVtex", 2);
            break;
        case 36: case 18: // YV12/YV24 (plane order Y/V/U)
            shader.setInt("uYtex", 0);
            shader.setInt("uVtex", 1);
            shader.setInt("uUtex", 2);
            break;
        case 54: // RGBP
            shader.setInt("uRtex", 0);
            shader.setInt("uGtex", 1);
            shader.setInt("uBtex", 2);
            break;
        case 55: // BGRP
            shader.setInt("uRtex", 2);
            shader.setInt("uGtex", 1);
            shader.setInt("uBtex", 0);
            break;
        case 19: // YV32
            shader.setInt("uYtex", 0);
            shader.setInt("uVtex", 1);
            shader.setInt("uUtex", 2);
            shader.setInt("uAtex", 3);
            break;
        }
    } else if (!textures.empty()) {
        // Single texture: bind to unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures[0]);
        shader.setInt("display", 0);
    }

    // Set resolution uniform (used by some shaders)
    shader.setVec2("res", (float)width, (float)height);

    // Draw
    renderQuad();
    glFinish();

    // Read back. Force tightly-packed rows so non-multiple-of-4 widths work.
    GLint prevPackAlign = 4;
    glGetIntegerv(GL_PACK_ALIGNMENT, &prevPackAlign);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, out_rgba);
    glPixelStorei(GL_PACK_ALIGNMENT, prevPackAlign);

    // Restore caller GL state.
    for (int i = 0; i < (int)textures.size(); i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture((GLenum)prevActiveTex);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFBO);
    glUseProgram((GLuint)prevProgram);
    glBindVertexArray((GLuint)prevVAO);
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    glClearColor(prevClearColor[0], prevClearColor[1], prevClearColor[2], prevClearColor[3]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpackAlign);

    // Free input plane textures so repeated calls don't accumulate GPU memory.
    deleteTextures();
    return true;
}
