#include "formatconv.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "imageformat.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <map>
#include <vector>

// ============================================================================
// Debug logging — writes to file since stderr is invisible in Windows GUI
// ============================================================================
static FILE* g_debugLog = nullptr;
static bool g_debugEn = true;
static void DbgInit() {
    if (!g_debugLog && g_debugEn) g_debugLog = fopen("glconv_debug.log", "a");
}
#define DBG(fmt, ...) do { DbgInit(); if (g_debugLog) fprintf(g_debugLog, fmt "\n", ##__VA_ARGS__); } while(0)
#define DBG_FLUSH() do { if (g_debugLog) fflush(g_debugLog); } while(0)

static void dbg_check_gl_error(const char* where) {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        DBG("GL_ERROR at %s: 0x%X", where, err);
    }
}

using namespace Format;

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
    case IMAGE_FORMAT_NV12:
    case IMAGE_FORMAT_NV21:
        pd.count = 2;
        pd.planes[0] = { 0,          w,   h,     1, 1 };
        pd.planes[1] = { w * h,      w / 2,   h / 2, 1, 2 };
        break;
    case IMAGE_FORMAT_NV16:
    case IMAGE_FORMAT_NV61:
    case IMAGE_FORMAT_P208: // semi-planar 4:2:2, same layout as NV16
        pd.count = 2;
        pd.planes[0] = { 0,          w,   h,     1, 1 };
        pd.planes[1] = { w * h,      w / 2,   h,     1, 2 };
        break;
    case IMAGE_FORMAT_NV11:
        pd.count = 2;
        pd.planes[0] = { 0,          w,     h,   1, 1 };
        pd.planes[1] = { w * h,      w / 4, h,   1, 2 };
        break;
        // --- Two-texture semi-planar (10/16-bit) ---
        // P010/P016: Y plane w*h*2 bytes; UV interleaved plane has (w/2)*(h/2)
        // pairs, each pair = 2 channels x 2 bytes = 4 bytes -> total w*h bytes.
    case IMAGE_FORMAT_P010:
    case IMAGE_FORMAT_P016:
        pd.count = 2;
        pd.planes[0] = { 0,              w,     h,     2, 1 };
        pd.planes[1] = { w * h * 2,      w / 2, h / 2, 2, 2 };
        break;
        // --- Three-texture planar (8-bit) ---
    case IMAGE_FORMAT_I420:
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w / 2, h / 2,   1, 1 };
        pd.planes[2] = { w * h + w * h / 4,    w / 2, h / 2,   1, 1 };
        break;
    case IMAGE_FORMAT_YV12:
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w / 2, h / 2,   1, 1 }; // V
        pd.planes[2] = { w * h + w * h / 4,    w / 2, h / 2,   1, 1 }; // U
        break;
    case IMAGE_FORMAT_444P:
    case IMAGE_FORMAT_YV24:
        pd.count = 3;
        pd.planes[0] = { 0,            w,   h,   1, 1 };
        pd.planes[1] = { w * h,        w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,    w,   h,   1, 1 };
        break;
    case IMAGE_FORMAT_422V: // 440 subsampling
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w,   h / 2,   1, 1 };
        pd.planes[2] = { w * h + w * h / 2,    w,   h / 2,   1, 1 };
        break;
    case IMAGE_FORMAT_411P:
    case IMAGE_FORMAT_411R:
        pd.count = 3;
        pd.planes[0] = { 0,                w,   h,     1, 1 };
        pd.planes[1] = { w * h,            w / 4, h,     1, 1 };
        pd.planes[2] = { w * h + w * h / 4,    w / 4, h,     1, 1 };
        break;
        // --- Three-texture planar (10-bit) ---
    case IMAGE_FORMAT_I010:
        pd.count = 3;
        pd.planes[0] = { 0,                  w,   h,     2, 1 };
        pd.planes[1] = { w * h * 2,          w / 2, h / 2,   2, 1 };
        pd.planes[2] = { w * h * 2 + w * h / 2,  w / 2, h / 2,   2, 1 };
        break;
        // --- Three-texture planar RGB ---
    case IMAGE_FORMAT_RGBP:
        pd.count = 3;
        pd.planes[0] = { 0,            w,   h,   1, 1 };
        pd.planes[1] = { w * h,        w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,    w,   h,   1, 1 };
        break;
    case IMAGE_FORMAT_BGRP:
        pd.count = 3;
        pd.planes[0] = { 0,            w,   h,   1, 1 };
        pd.planes[1] = { w * h,        w,   h,   1, 1 };
        pd.planes[2] = { w * h * 2,    w,   h,   1, 1 };
        break;
        // --- Four-texture ---
    case IMAGE_FORMAT_YV32:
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
    : vao_(0), vbo_(0), ebo_(0), fbo_(0), fboTexture_(0), fboWidth_(0), fboHeight_(0) {
}

GLFormatConverter::~GLFormatConverter() {
    DeleteTextures();
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (ebo_) glDeleteBuffers(1, &ebo_);
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
    if (fboTexture_) glDeleteTextures(1, &fboTexture_);
}

void GLFormatConverter::DeleteTextures() {
    for (auto t : textures_) {
        glDeleteTextures(1, &t);
    }
    textures_.clear();
}

// ============================================================================
// Texture upload helpers
// ============================================================================

unsigned int GLFormatConverter::UploadTexture8(const void* data, int w, int h, int channels) {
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
    GLint oldAlign;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &oldAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, oldAlign);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures_.push_back(tex);
    return tex;
}

unsigned int GLFormatConverter::UploadTexture16(const void* data, int w, int h, int channels) {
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
    GLint oldAlign;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &oldAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_SHORT, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, oldAlign);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures_.push_back(tex);
    return tex;
}

unsigned int GLFormatConverter::UploadTextureUI8(const void* data, int w, int h, int channels) {
    GLint internalFormat = (channels == 2) ? GL_RG8UI : GL_RGBA8UI;
    GLenum format = (channels == 2) ? GL_RG_INTEGER : GL_RGBA_INTEGER;
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLint oldAlign;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &oldAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, oldAlign);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures_.push_back(tex);
    return tex;
}

unsigned int GLFormatConverter::UploadTextureUI16(const void* data, int w, int h, int channels) {
    GLint internalFormat = (channels == 2) ? GL_RG16UI : GL_RGBA16UI;
    GLenum format = (channels == 2) ? GL_RG_INTEGER : GL_RGBA_INTEGER;
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLint oldAlign;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &oldAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, GL_UNSIGNED_SHORT, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, oldAlign);
    glBindTexture(GL_TEXTURE_2D, 0);
    textures_.push_back(tex);
    return tex;
}

// ============================================================================
// FBO management
// ============================================================================

bool GLFormatConverter::GenerateFBO(int width, int height) {
    // Reuse existing FBO if size matches
    if (fbo_ != 0 && fboWidth_ == width && fboHeight_ == height)
        return true;

    // Clean up old FBO and texture if size changed
    if (fbo_) { glDeleteFramebuffers(1, &fbo_); fbo_ = 0; }
    if (fboTexture_) { glDeleteTextures(1, &fboTexture_); fboTexture_ = 0; }

    glGenFramebuffers(1, &fbo_);
    dbg_check_gl_error("after glGenFramebuffers");
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    dbg_check_gl_error("after glBindFramebuffer");
    glGenTextures(1, &fboTexture_);
    dbg_check_gl_error("after glGenTextures");
    glBindTexture(GL_TEXTURE_2D, fboTexture_);
    dbg_check_gl_error("after glBindTexture");
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    dbg_check_gl_error("after glTexImage2D");
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    dbg_check_gl_error("after glTexParameteri");
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    dbg_check_gl_error("after glTexParameteri");
    glBindTexture(GL_TEXTURE_2D, 0);
    dbg_check_gl_error("after glBindTexture");
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTexture_, 0);
    dbg_check_gl_error("after glFramebufferTexture2D");
    // Color-only FBO: no depth/stencil needed for a full-screen quad pass.

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        DBG("GLFormatConverter: FBO not complete");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    dbg_check_gl_error("after glBindFramebuffer");
    fboWidth_ = width;
    fboHeight_ = height;
    return true;
}

// ============================================================================
// Full-screen quad rendering
// ============================================================================

void GLFormatConverter::GenerateQuad() {
    if (!vao_) {
        glGenVertexArrays(1, &vao_);
        dbg_check_gl_error("after glGenVertexArrays(vao_)");
    }
    if (!vbo_)
    {
        glGenBuffers(1, &vbo_);
        dbg_check_gl_error("after glGenBuffers(vbo_)");
    }
    if (!ebo_)
    {
        glGenBuffers(1, &ebo_);
        dbg_check_gl_error("after glGenBuffers(ebo_)");

    }
    DBG("  GenerateQuad: vbo_=%u ebo_=%u (glGetError=0x%X)", vbo_, ebo_, glGetError());
    glBindVertexArray(vao_);
    DBG("  GenerateQuad: after BindVertexArray (glGetError=0x%X)", glGetError());
    float vertices[] = {
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
    };
    unsigned int indices[] = { 0, 1, 2, 0, 2, 3 };
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    DBG("  GenerateQuad: after vbo_ BufferData (glGetError=0x%X)", glGetError());
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    DBG("  GenerateQuad: after ebo_ BufferData (glGetError=0x%X)", glGetError());
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    DBG("  GenerateQuad: after vao_ setup (glGetError=0x%X)", glGetError());
    glBindVertexArray(0);
    DBG("  GenerateQuad: before DrawElements (glGetError=0x%X)", glGetError());
}

// ============================================================================
// Shader selection
// ============================================================================

static const char* selectShaderName(int format) {
    switch (format) {
        // --- RGB passthrough (single sampler2D, 'display') ---
    case IMAGE_FORMAT_RGB24:  // uploaded as GL_RGB8, sample.rgba already correct
    case IMAGE_FORMAT_RGBA:   // uploaded as GL_RGBA8 (R,G,B,A)
    case IMAGE_FORMAT_RGBX:   // same as RGBA, ignore X (alpha forced to 1 by shader)
        return conv_rgb24_to_rgba_content;

        // --- RGB channel swizzle (single texture, sampler2D) ---
    case IMAGE_FORMAT_BGRA:  return conv_bgra_to_rgba_content;
    case IMAGE_FORMAT_ARGB:  return conv_argb_to_rgba_content;
    case IMAGE_FORMAT_ABGR:  return conv_abgr_to_rgba_content;
    case IMAGE_FORMAT_BGR24: return conv_bgr24_to_rgba_content;
    case IMAGE_FORMAT_BGRX:  return conv_bgra_to_rgba_content; // BGR + ignored X
    case IMAGE_FORMAT_XRGB:  return conv_argb_to_rgba_content;
    case IMAGE_FORMAT_XBGR:  return conv_abgr_to_rgba_content;

        // --- Packed RGB (usampler2D) ---
    case IMAGE_FORMAT_RGB565:  return conv_rgb565_to_rgba_content;
    case IMAGE_FORMAT_BGR565:  return conv_bgr565_to_rgba_content;
    case IMAGE_FORMAT_A1RGB5:  return conv_a1rgb5_to_rgba_content;
    case IMAGE_FORMAT_X1RGB5:  return conv_a1rgb5_to_rgba_content;
    case IMAGE_FORMAT_ARGB4:   return conv_argb4_to_rgba_content;
    case IMAGE_FORMAT_XRGB4:   return conv_argb4_to_rgba_content;
    case IMAGE_FORMAT_AR30:    return conv_ar30_to_rgba_content;
    case IMAGE_FORMAT_AB30:    return conv_ab30_to_rgba_content;
    case IMAGE_FORMAT_ARGB64:  return conv_argb64_to_rgba_content;
    case IMAGE_FORMAT_ABGR64:  return conv_abgr64_to_rgba_content;

        // --- Grayscale ---
    case IMAGE_FORMAT_Y8:
    case IMAGE_FORMAT_Y800:
        return conv_y8_to_rgba_content;
    case IMAGE_FORMAT_Y16: return conv_y16_to_rgba_content;

        // --- Packed YUV (single texture) ---
    case IMAGE_FORMAT_YUV:  return conv_yuv_to_rgba_content;
    case IMAGE_FORMAT_AYUV: return conv_ayuv_to_rgba_content;
    case IMAGE_FORMAT_YUY2: return conv_yuy2_to_rgba_content;
    case IMAGE_FORMAT_VYUY: return conv_vyuy_to_rgba_content;
    case IMAGE_FORMAT_YVYU: return conv_yvyu_to_rgba_content;
    case IMAGE_FORMAT_Y410: return conv_y410_to_rgba_content;
    case IMAGE_FORMAT_Y416: return conv_y416_to_rgba_content;

        // --- Multi-texture YUV ---
    case IMAGE_FORMAT_NV12: return conv_nv12_to_rgba_content;
    case IMAGE_FORMAT_NV21: return conv_nv21_to_rgba_content;
    case IMAGE_FORMAT_NV16: return conv_nv16_to_rgba_content;
    case IMAGE_FORMAT_NV61: return conv_nv61_to_rgba_content;
    case IMAGE_FORMAT_NV11: return conv_nv11_to_rgba_content;
    case IMAGE_FORMAT_P010: return conv_p010_to_rgba_content;
    case IMAGE_FORMAT_P016: return conv_p016_to_rgba_content;
    case IMAGE_FORMAT_I420: return conv_i420_to_rgba_content;
    case IMAGE_FORMAT_YV12: return conv_yv12_to_rgba_content;
    case IMAGE_FORMAT_444P: return conv_444p_to_rgba_content;
    case IMAGE_FORMAT_YV24: return conv_yv24_to_rgba_content;
    case IMAGE_FORMAT_422V: return conv_422v_to_rgba_content;
    case IMAGE_FORMAT_411P: return conv_411p_to_rgba_content;
    case IMAGE_FORMAT_411R: return conv_411r_to_rgba_content;
    case IMAGE_FORMAT_P208: return conv_p208_to_rgba_content;
    case IMAGE_FORMAT_I010: return conv_i010_to_rgba_content;
    case IMAGE_FORMAT_RGBP: return conv_rgbp_to_rgba_content;
    case IMAGE_FORMAT_BGRP: return conv_bgrp_to_rgba_content;
    case IMAGE_FORMAT_YV32: return conv_yv32_to_rgba_content;

        // --- RAW Bayer ---
    case IMAGE_FORMAT_BAYER8_RGGB: return conv_bayer8_rggb_to_rgba_content;
    case IMAGE_FORMAT_BAYER8_GRBG: return conv_bayer8_grbg_to_rgba_content;
    case IMAGE_FORMAT_BAYER8_BGGR: return conv_bayer8_bggr_to_rgba_content;
    case IMAGE_FORMAT_BAYER8_GBRG: return conv_bayer8_gbrg_to_rgba_content;

    default:
        return NULL;
    }
}

// ============================================================================
// Main convert entry point
// ============================================================================

bool GLFormatConverter::Convert(unsigned char* data, int format, int width, int height, unsigned char* out_rgba) {
    if (!data || !out_rgba || width <= 0 || height <= 0) return false;

    // === DEBUG: check GL context and source data ===
    {
        GLFWwindow* ctx = glfwGetCurrentContext();
        DBG("=== GLFormatConverter::Convert() entry ===");
        DBG("  GL context: %p", (void*)ctx);
        DBG("  format=%d size=%dx%d", format, width, height);
        DBG("  src[0..15]: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x",
            (unsigned)data[0], (unsigned)data[1], (unsigned)data[2], (unsigned)data[3],
            (unsigned)data[4], (unsigned)data[5], (unsigned)data[6], (unsigned)data[7],
            (unsigned)data[8], (unsigned)data[9], (unsigned)data[10], (unsigned)data[11],
            (unsigned)data[12], (unsigned)data[13], (unsigned)data[14], (unsigned)data[15]);
        // Bound the scans by the actual source buffer size: not every format
        // carries a chroma plane (Y8/BAYER8 are w*h bytes), so reading a UV
        // region unconditionally would over-read the caller's buffer.
        const size_t srcBytes = static_cast<size_t>(Format::CalculateImageSize(
            static_cast<unsigned>(width), static_cast<unsigned>(height), format));
        // Check if Y plane is all zeros
        bool yAllZero = true;
        for (size_t i = 0; i < srcBytes && yAllZero; i++)
            if (data[i] != 0) yAllZero = false;
        DBG("  Y plane all-zero: %s", yAllZero ? "YES" : "NO");
        // Check if UV plane is all zeros (only when the buffer really holds one)
        const size_t uvOff = static_cast<size_t>(width) * static_cast<size_t>(height);
        const size_t uvSize = static_cast<size_t>(width / 2) * static_cast<size_t>(height / 2) * 2;
        const bool hasUV = (uvOff + uvSize <= srcBytes);
        bool uvAllZero = true;
        if (hasUV)
            for (size_t i = 0; i < uvSize && uvAllZero; i++)
                if (data[uvOff + i] != 0) uvAllZero = false;
        DBG("  UV plane all-zero: %s", hasUV ? (uvAllZero ? "YES" : "NO") : "N/A");
        // Query GL version
        {
            int major = 0, minor = 0;
            glGetIntegerv(GL_MAJOR_VERSION, &major);
            glGetIntegerv(GL_MINOR_VERSION, &minor);
            GLenum verr = glGetError();
            DBG("  GL version: %d.%d (err=0x%X)", major, minor, verr);
        }
        DBG_FLUSH();
    }
    // Force a clean fixed-function state for the full-screen quad pass so the
    // conversion result doesn't depend on whatever the caller had enabled.
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    DeleteTextures();

    // Determine if this is a multi-texture format
    PlaneDesc pd = getPlaneDesc(format, width, height);

    if (pd.count > 0) {
        // --- Multi-texture path ---
        for (int i = 0; i < pd.count; i++) {
            auto& p = pd.planes[i];
            const void* planeData = data + p.offset;
            if (p.bpp == 1) {
                UploadTexture8(planeData, p.width, p.height, p.channels);
            }
            else {
                UploadTexture16(planeData, p.width, p.height, p.channels);
            }
        }
    }
    else {
        // --- Single-texture path ---
        switch (format) {
        case IMAGE_FORMAT_RGB24:
        case IMAGE_FORMAT_BGR24:
            UploadTexture8(data, width, height, 3);
            break;
        case IMAGE_FORMAT_RGBA:
        case IMAGE_FORMAT_BGRA:
        case IMAGE_FORMAT_ARGB:
        case IMAGE_FORMAT_ABGR:
        case IMAGE_FORMAT_RGBX:
        case IMAGE_FORMAT_BGRX:
        case IMAGE_FORMAT_XRGB:
        case IMAGE_FORMAT_XBGR:
        case IMAGE_FORMAT_AYUV:
            UploadTexture8(data, width, height, 4);
            break;
        case IMAGE_FORMAT_YUV:
            // 24 bpp packed YUV444 (3 B/px).  Must match the 3-channel blend
            // sampled by conv_yuv_to_rgba_content; a 4-channel upload over-reads.
            UploadTexture8(data, width, height, 3);
            break;
        case IMAGE_FORMAT_RGB565:
        case IMAGE_FORMAT_BGR565:
        case IMAGE_FORMAT_A1RGB5:
        case IMAGE_FORMAT_X1RGB5:
        case IMAGE_FORMAT_ARGB4:
        case IMAGE_FORMAT_XRGB4:
            UploadTextureUI8(data, width, height, 2);
            break;
        case IMAGE_FORMAT_AR30:
        case IMAGE_FORMAT_AB30:
        case IMAGE_FORMAT_Y410:
            UploadTextureUI8(data, width, height, 4);
            break;
        case IMAGE_FORMAT_ARGB64:
        case IMAGE_FORMAT_ABGR64:
        case IMAGE_FORMAT_Y416:
            UploadTextureUI16(data, width, height, 4);
            break;
        case IMAGE_FORMAT_YUY2:
        case IMAGE_FORMAT_VYUY:
        case IMAGE_FORMAT_YVYU:
            UploadTextureUI8(data, width / 2, height, 4);
            break;
        case IMAGE_FORMAT_Y8:
        case IMAGE_FORMAT_Y800:
        case IMAGE_FORMAT_BAYER8_RGGB:
        case IMAGE_FORMAT_BAYER8_GRBG:
        case IMAGE_FORMAT_BAYER8_BGGR:
        case IMAGE_FORMAT_BAYER8_GBRG:
            UploadTexture8(data, width, height, 1);
            break;
        case IMAGE_FORMAT_Y16:
            UploadTexture16(data, width, height, 1);
            break;
        default:
            DBG("GLFormatConverter: unsupported format %d \n", format);
            return false;
        }
    }

    // Select shader
    const char* fragShader = selectShaderName(format);
    if (!fragShader) {
        DBG("GLFormatConverter: no shader for format %d \n", format);
        return false;
    }

    // Ensure FBO
    if (!GenerateFBO(width, height)) return false;
    
    ShaderLoader shader(default_content, fragShader);

    // Draw
    GenerateQuad();
    dbg_check_gl_error("after GenerateQuad()");
    // Render to FBO
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    dbg_check_gl_error("after BindFramebuffer(FBO)");
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    shader.Use();
    // Bind textures_ and set uniforms
    if (pd.count > 0) {
        // Multi-texture: bind each plane to a separate texture unit
        for (int i = 0; i < pd.count && i < (int)textures_.size(); i++) {
            glActiveTexture(GL_TEXTURE0 + i);
            glBindTexture(GL_TEXTURE_2D, textures_[i]);
        }
        // Set sampler uniforms based on format
        switch (format) {
        case IMAGE_FORMAT_NV12:
        case IMAGE_FORMAT_NV21:
        case IMAGE_FORMAT_NV16:
        case IMAGE_FORMAT_NV61:
        case IMAGE_FORMAT_NV11:
        case IMAGE_FORMAT_P010:
        case IMAGE_FORMAT_P016:
        case IMAGE_FORMAT_P208: // semi-planar 4:2:2
            shader.SetInt("uYtex", 0);
            shader.SetInt("uUVtex", 1);
            break;
        case IMAGE_FORMAT_I420:
        case IMAGE_FORMAT_444P:
        case IMAGE_FORMAT_422V:
        case IMAGE_FORMAT_411P:
        case IMAGE_FORMAT_411R:
        case IMAGE_FORMAT_I010:
            shader.SetInt("uYtex", 0);
            shader.SetInt("uUtex", 1);
            shader.SetInt("uVtex", 2);
            break;
        case IMAGE_FORMAT_YV12:
        case IMAGE_FORMAT_YV24: // plane order Y/V/U
            shader.SetInt("uYtex", 0);
            shader.SetInt("uVtex", 1);
            shader.SetInt("uUtex", 2);
            break;
        case IMAGE_FORMAT_RGBP:
            shader.SetInt("uRtex", 0);
            shader.SetInt("uGtex", 1);
            shader.SetInt("uBtex", 2);
            break;
        case IMAGE_FORMAT_BGRP:
            shader.SetInt("uRtex", 2);
            shader.SetInt("uGtex", 1);
            shader.SetInt("uBtex", 0);
            break;
        case IMAGE_FORMAT_YV32:
            shader.SetInt("uYtex", 0);
            shader.SetInt("uVtex", 1);
            shader.SetInt("uUtex", 2);
            shader.SetInt("uAtex", 3);
            break;
        }
    }
    else if (!textures_.empty()) {
        // Single texture: bind to unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures_[0]);
        shader.SetInt("display", 0);
    }

    // Set resolution uniform (used by some shaders)
    shader.SetVec2("res", (float)width, (float)height);

    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

    // Read back FBO result. Force tightly-packed rows so non-multiple-of-4 widths work.
    GLint prevPackAlign;
    glGetIntegerv(GL_PACK_ALIGNMENT, &prevPackAlign);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, out_rgba);
    dbg_check_gl_error("after glReadPixels()");
    glPixelStorei(GL_PACK_ALIGNMENT, prevPackAlign);
    glBindVertexArray(0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    // Restore caller GL state.
    for (int i = 0; i < (int)textures_.size(); i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    // Free input plane textures_ so repeated calls don't accumulate GPU memory.
    DeleteTextures();
    DBG_FLUSH();
    return true;
}
