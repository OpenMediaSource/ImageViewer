#include "formatconv.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include "glfuncs.h"
#include "imageformat.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <vector>

// ============================================================================
// Debug logging — writes to file since stderr is invisible in Windows GUI
// ============================================================================
static FILE* g_debugLog = nullptr;
static void dbg_init() {
    if (!g_debugLog) g_debugLog = fopen("glconv_debug.log", "w");
}
#define DBG(fmt, ...) do { dbg_init(); if (g_debugLog) fprintf(g_debugLog, fmt "\n", ##__VA_ARGS__); } while(0)
#define DBG_FLUSH() do { if (g_debugLog) fflush(g_debugLog); } while(0)

static void dbg_check_gl_error(const char* where) {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        DBG("GL_ERROR at %s: 0x%X", where, err);
    }
}

using namespace NsFormat;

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
    glGenFramebuffers(1, &fbo);
    dbg_check_gl_error("after glGenFramebuffers");
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    dbg_check_gl_error("after glBindFramebuffer");
    glGenTextures(1, &fboTexture);
    dbg_check_gl_error("after glGenTextures");
    glBindTexture(GL_TEXTURE_2D, fboTexture);
    dbg_check_gl_error("after glBindTexture");
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    dbg_check_gl_error("after glTexImage2D");
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    dbg_check_gl_error("after glTexParameteri");
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    dbg_check_gl_error("after glTexParameteri");
    glBindTexture(GL_TEXTURE_2D, 0);
    dbg_check_gl_error("after glBindTexture");
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTexture, 0);
    dbg_check_gl_error("after glFramebufferTexture2D");
    // Color-only FBO: no depth/stencil needed for a full-screen quad pass.

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        DBG("GLFormatConverter: FBO not complete");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    dbg_check_gl_error("after glBindFramebuffer");
    fboWidth = width;
    fboHeight = height;
    return true;
}

// ============================================================================
// Full-screen quad rendering
// ============================================================================

void GLFormatConverter::renderQuad() {
    if (!VAO) {
        GLenum e1 = glGetError(); // clear stale errors
        float vertices[] = {
            -1.0f, -1.0f,  0.0f, 0.0f,
             1.0f, -1.0f,  1.0f, 0.0f,
             1.0f,  1.0f,  1.0f, 1.0f,
            -1.0f,  1.0f,  0.0f, 1.0f,
        };
        unsigned int indices[] = { 0, 1, 2, 0, 2, 3 };
        glGenVertexArrays(1, &VAO);
        DBG("  renderQuad: VAO=%u (glGetError=0x%X)", VAO, glGetError());
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);
        DBG("  renderQuad: VBO=%u EBO=%u (glGetError=0x%X)", VBO, EBO, glGetError());
        glBindVertexArray(VAO);
        DBG("  renderQuad: after BindVertexArray (glGetError=0x%X)", glGetError());
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        DBG("  renderQuad: after VBO BufferData (glGetError=0x%X)", glGetError());
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
        DBG("  renderQuad: after EBO BufferData (glGetError=0x%X)", glGetError());
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(1);
        DBG("  renderQuad: after VAO setup (glGetError=0x%X)", glGetError());
    }
    glBindVertexArray(VAO);
    DBG("  renderQuad: before DrawElements (glGetError=0x%X)", glGetError());
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    DBG("  renderQuad: after DrawElements (glGetError=0x%X)", glGetError());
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
    case IMAGE_FORMAT_RAW8_RGGB: return conv_raw8_rggb_to_rgba_content;
    case IMAGE_FORMAT_RAW8_GRBG: return conv_raw8_grbg_to_rgba_content;
    case IMAGE_FORMAT_RAW8_BGGR: return conv_raw8_bggr_to_rgba_content;
    case IMAGE_FORMAT_RAW8_GBRG: return conv_raw8_gbrg_to_rgba_content;

    default:
        return NULL;
    }
}

// ============================================================================
// Main convert entry point
// ============================================================================

bool GLFormatConverter::convert(unsigned char* data, int format, int width, int height, unsigned char* out_rgba) {
    if (!data || !out_rgba || width <= 0 || height <= 0) return false;

    // === DEBUG: check GL context and source data ===
#ifdef _WIN32
    HGLRC ctx = wglGetCurrentContext();
    HDC dc = wglGetCurrentDC();
    DBG("=== GLFormatConverter::convert() entry ===");
    DBG("  GL context: ctx=%p dc=%p", (void*)ctx, (void*)dc);
    DBG("  format=%d size=%dx%d", format, width, height);
    DBG("  src[0..15]: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x",
        (unsigned)data[0], (unsigned)data[1], (unsigned)data[2], (unsigned)data[3],
        (unsigned)data[4], (unsigned)data[5], (unsigned)data[6], (unsigned)data[7],
        (unsigned)data[8], (unsigned)data[9], (unsigned)data[10], (unsigned)data[11],
        (unsigned)data[12], (unsigned)data[13], (unsigned)data[14], (unsigned)data[15]);
    // Check if Y plane is all zeros
    bool yAllZero = true;
    for (int i = 0; i < width * height && yAllZero; i++)
        if (data[i] != 0) yAllZero = false;
    DBG("  Y plane all-zero: %s", yAllZero ? "YES" : "NO");
    // Check if UV plane is all zeros
    bool uvAllZero = true;
    int uvOff = width * height;
    int uvSize = (width / 2) * (height / 2) * 2;
    for (int i = 0; i < uvSize && uvAllZero; i++)
        if (data[uvOff + i] != 0) uvAllZero = false;
    DBG("  UV plane all-zero: %s", uvAllZero ? "YES" : "NO");
    // Query GL version
    {
        int major = 0, minor = 0;
        glGetIntegerv(0x821B /* GL_MAJOR_VERSION */, &major);
        glGetIntegerv(0x821C /* GL_MINOR_VERSION */, &minor);
        GLenum verr = glGetError();
        DBG("  GL version: %d.%d (err=0x%X)", major, minor, verr);
    }
    DBG_FLUSH();
#endif

    // Save GL state we will modify so we don't surprise the caller.
    GLint prevFBO = 0;
    GLint prevProgram = 0;
    GLint prevVAO = 0;
    GLint prevActiveTex = GL_TEXTURE0;
    GLint prevViewport[4] = {0, 0, 0, 0};
    GLfloat prevClearColor[4] = {0, 0, 0, 0};
    GLint prevUnpackAlign = 4;
    GLboolean prevDepthTest = GL_FALSE;
    GLboolean prevBlend = GL_FALSE;
    GLboolean prevCullFace = GL_FALSE;
    GLboolean prevScissor = GL_FALSE;
    GLboolean prevStencil = GL_FALSE;
    GLboolean prevColorMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFBO);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVAO);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClearColor);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);
    prevDepthTest = glIsEnabled(GL_DEPTH_TEST);
    prevBlend = glIsEnabled(GL_BLEND);
    prevCullFace = glIsEnabled(GL_CULL_FACE);
    prevScissor = glIsEnabled(GL_SCISSOR_TEST);
    prevStencil = glIsEnabled(GL_STENCIL_TEST);
    glGetBooleanv(GL_COLOR_WRITEMASK, prevColorMask);

    // Force a clean fixed-function state for the full-screen quad pass so the
    // conversion result doesn't depend on whatever the caller had enabled.
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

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
            }
            else {
                uploadTexture16(planeData, p.width, p.height, p.channels);
            }
        }
    }
    else {
        // --- Single-texture path ---
        switch (format) {
        case IMAGE_FORMAT_RGB24:
        case IMAGE_FORMAT_BGR24:
            uploadTexture8(data, width, height, 3);
            break;
        case IMAGE_FORMAT_RGBA:
        case IMAGE_FORMAT_BGRA:
        case IMAGE_FORMAT_ARGB:
        case IMAGE_FORMAT_ABGR:
        case IMAGE_FORMAT_RGBX:
        case IMAGE_FORMAT_BGRX:
        case IMAGE_FORMAT_XRGB:
        case IMAGE_FORMAT_XBGR:
        case IMAGE_FORMAT_YUV:
        case IMAGE_FORMAT_AYUV:
            uploadTexture8(data, width, height, 4);
            break;
        case IMAGE_FORMAT_RGB565:
        case IMAGE_FORMAT_BGR565:
        case IMAGE_FORMAT_A1RGB5:
        case IMAGE_FORMAT_X1RGB5:
        case IMAGE_FORMAT_ARGB4:
        case IMAGE_FORMAT_XRGB4:
            uploadTextureUI8(data, width, height, 2);
            break;
        case IMAGE_FORMAT_AR30:
        case IMAGE_FORMAT_AB30:
        case IMAGE_FORMAT_Y410:
            uploadTextureUI8(data, width, height, 4);
            break;
        case IMAGE_FORMAT_ARGB64:
        case IMAGE_FORMAT_ABGR64:
        case IMAGE_FORMAT_Y416:
            uploadTextureUI16(data, width, height, 4);
            break;
        case IMAGE_FORMAT_YUY2:
        case IMAGE_FORMAT_VYUY:
        case IMAGE_FORMAT_YVYU:
            uploadTextureUI8(data, width / 2, height, 4);
            break;
        case IMAGE_FORMAT_Y8:
        case IMAGE_FORMAT_Y800:
        case IMAGE_FORMAT_RAW8_RGGB:
        case IMAGE_FORMAT_RAW8_GRBG:
        case IMAGE_FORMAT_RAW8_BGGR:
        case IMAGE_FORMAT_RAW8_GBRG:
            uploadTexture8(data, width, height, 1);
            break;
        case IMAGE_FORMAT_Y16:
            uploadTexture16(data, width, height, 1);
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
    if (!ensureFBO(width, height)) return false;

    // Render to FBO
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    dbg_check_gl_error("after BindFramebuffer(FBO)");
    glViewport(0, 0, width, height);
    // Core Profile: user FBO draw buffers default to NONE — must set explicitly
    GLenum drawBufs[] = { GL_COLOR_ATTACHMENT0 };
    glDrawBuffers(1, drawBufs);
    dbg_check_gl_error("after glDrawBuffers");
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // ========================================================================
    // DEBUG: FBO test — clear to red and read back 1 pixel
    // ========================================================================
    {
        glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glFinish();
        unsigned char test[4] = { 0 };
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, test);
        GLenum err = glGetError();
        DBG("  FBO test: R=%d G=%d B=%d A=%d (err=0x%X)",
            (int)test[0], (int)test[1], (int)test[2], (int)test[3], err);
        // Restore black clear color for actual render
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    dbg_check_gl_error("after FBO test (before ShaderLoader)");
    {
        GLint _rfb = 0; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &_rfb);
        DBG("  readFB after FBO test: %u", _rfb);
    }

    ShaderLoader shader(default_content, fragShader);
    dbg_check_gl_error("after ShaderLoader constructor");
    DBG("  Shader valid: %s", shader.isValid() ? "YES" : "NO");
    if (!shader.isValid()) {
        DBG("  ERROR: Shader compilation/linking failed for format %d", (int)format);
        DBG_FLUSH();
        return false;
    }
    // DEBUG: precise error check around shader.use()
    {
        GLenum pre = glGetError();
        DBG("  pre-shader.use() stale err: 0x%X programID=%u", pre, shader.getProgramID());

        // Test: does glUseProgram(0) also generate error?
        glUseProgram(0);
        GLenum err0 = glGetError();
        DBG("  glUseProgram(0) err: 0x%X", err0);

        shader.use();
        GLenum post = glGetError();
        DBG("  post-shader.use() err: 0x%X", post);
    }
    {
        GLint _rfb = 0; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &_rfb);
        DBG("  readFB after shader.use(): %u", _rfb);
    }

    // Bind textures and set uniforms
    if (pd.count > 0) {
        // Multi-texture: bind each plane to a separate texture unit
        for (int i = 0; i < pd.count && i < (int)textures.size(); i++) {
            glActiveTexture(GL_TEXTURE0 + i);
            glBindTexture(GL_TEXTURE_2D, textures[i]);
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
            shader.setInt("uYtex", 0);
            shader.setInt("uUVtex", 1);
            break;
        case IMAGE_FORMAT_I420:
        case IMAGE_FORMAT_444P:
        case IMAGE_FORMAT_422V:
        case IMAGE_FORMAT_411P:
        case IMAGE_FORMAT_411R:
        case IMAGE_FORMAT_I010:
            shader.setInt("uYtex", 0);
            shader.setInt("uUtex", 1);
            shader.setInt("uVtex", 2);
            break;
        case IMAGE_FORMAT_YV12:
        case IMAGE_FORMAT_YV24: // plane order Y/V/U
            shader.setInt("uYtex", 0);
            shader.setInt("uVtex", 1);
            shader.setInt("uUtex", 2);
            break;
        case IMAGE_FORMAT_RGBP:
            shader.setInt("uRtex", 0);
            shader.setInt("uGtex", 1);
            shader.setInt("uBtex", 2);
            break;
        case IMAGE_FORMAT_BGRP:
            shader.setInt("uRtex", 2);
            shader.setInt("uGtex", 1);
            shader.setInt("uBtex", 0);
            break;
        case IMAGE_FORMAT_YV32:
            shader.setInt("uYtex", 0);
            shader.setInt("uVtex", 1);
            shader.setInt("uUtex", 2);
            shader.setInt("uAtex", 3);
            break;
        }
    }
    else if (!textures.empty()) {
        // Single texture: bind to unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures[0]);
        shader.setInt("display", 0);
    }

    // Set resolution uniform (used by some shaders)
    shader.setVec2("res", (float)width, (float)height);
    {
        GLint _rfb = 0; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &_rfb);
        DBG("  readFB before green-clear: %u", _rfb);
    }

    // DEBUG: clear to green before draw, to test if shader overwrites
    {
        glClearColor(0.0f, 1.0f, 0.0f, 1.0f);  // green
        glClear(GL_COLOR_BUFFER_BIT);
        DBG("  pre-draw green-clear: test");
        // Probe: was green actually written to FBO?
        glFinish();
        unsigned char probe1[4] = { 0 };
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probe1);
        DBG("  post-green-clear FBO pixel: R=%d G=%d B=%d A=%d",
            (int)probe1[0], (int)probe1[1], (int)probe1[2], (int)probe1[3]);
        {
            GLint _dr = 0, _rr = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &_dr);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &_rr);
            DBG("  post-green-clear drawFB=%u readFB=%u", _dr, _rr);
        }
    }

    // Draw
    renderQuad();
    dbg_check_gl_error("after renderQuad()");

    // DEBUG: probe FBO right after draw, before final readback
    {
        GLint curDrawFB = 0, curReadFB = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &curDrawFB);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &curReadFB);
        glFinish();
        unsigned char probe2[4] = { 0 };
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probe2);
        DBG("  post-draw FBO pixel: R=%d G=%d B=%d A=%d (drawFB=%u readFB=%u shader=%u)",
            (int)probe2[0], (int)probe2[1], (int)probe2[2], (int)probe2[3],
            curDrawFB, curReadFB, shader.getProgramID());

        // Also probe the DEFAULT framebuffer (0) to see if shader rendered there
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        unsigned char probeDef[4] = { 0 };
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probeDef);
        DBG("  post-draw defaultFB pixel: R=%d G=%d B=%d A=%d",
            (int)probeDef[0], (int)probeDef[1], (int)probeDef[2], (int)probeDef[3]);
        // Re-bind our FBO
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)curDrawFB);
    }

    // Read back. Force tightly-packed rows so non-multiple-of-4 widths work.
    GLint prevPackAlign = 4;
    glGetIntegerv(GL_PACK_ALIGNMENT, &prevPackAlign);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, out_rgba);
    dbg_check_gl_error("after glReadPixels()");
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
    if (prevDepthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (prevBlend)     glEnable(GL_BLEND);      else glDisable(GL_BLEND);
    if (prevCullFace)  glEnable(GL_CULL_FACE);  else glDisable(GL_CULL_FACE);
    if (prevScissor)   glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (prevStencil)   glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
    glColorMask(prevColorMask[0], prevColorMask[1], prevColorMask[2], prevColorMask[3]);

    // Free input plane textures so repeated calls don't accumulate GPU memory.
    deleteTextures();
    DBG_FLUSH();
    return true;
}
