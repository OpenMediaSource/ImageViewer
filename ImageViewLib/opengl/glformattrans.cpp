#include "glformattrans.h"
#include "glbackend.h"
#include "glheadless.h"
#include "glrender.h"
#include "gputimer.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include <glad/glad.h>
#include "imageformat.h"
#include "imagecolormatrix.h"
#include "gl_debug.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ImageGL
{

static void dbg_check_gl_error(const char* where) {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        GlLog("GL_ERROR at %s: 0x%X\n", where, err);
    }
}

using namespace Format;

namespace {

// ============================================================================
// Internal GPU converter. The public surface is GlFormatConvert() below.
// ============================================================================
enum class OutputLayout { Rgba, Rgb24, Y8, Uv8, Y16, Uv16, Yuy2 };

class GLFormatConverter {
public:
    bool Convert(const unsigned char* data, int format, int width, int height,
                 unsigned char* out, int dstFormat);
    const std::string& LastError() const { return lastError_; }

private:
    unsigned int UploadTexture8(const void* data, int w, int h, int channels);
    unsigned int UploadTexture16(const void* data, int w, int h, int channels);
    unsigned int UploadTextureUI8(const void* data, int w, int h, int channels);
    unsigned int UploadTextureUI16(const void* data, int w, int h, int channels);

    void DeleteTextures();
    bool GenerateFBO(int width, int height, OutputLayout layout);
    bool GenerateQuad();
    bool RenderPass(const char* fragShader,
                    int targetWidth, int targetHeight, OutputLayout layout,
                    GLenum readFormat, GLenum readType, void* readOut,
                    const char* passName);
    bool EncodeRgbToYuv(int width, int height, unsigned char* out,
                        int dstFormat);

    GlFramebuffer fbo_;
    GlFullscreenQuad quad_;
    std::vector<GlTexture> textures_;
    std::string lastError_;
};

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
// Resource helpers
// ============================================================================

void GLFormatConverter::DeleteTextures() {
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
    GlTexture texture;
    std::string error;
    if (!texture.Create(w, h, internalFormat, format, GL_UNSIGNED_BYTE,
                        data, false, &error)) {
        GlLog("GLFormatConverter: texture upload failed: %s\n", error.c_str());
        return 0;
    }
    const unsigned int id = texture.id();
    textures_.push_back(std::move(texture));
    return id;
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
    GlTexture texture;
    std::string error;
    if (!texture.Create(w, h, internalFormat, format, GL_UNSIGNED_SHORT,
                        data, false, &error)) {
        GlLog("GLFormatConverter: texture upload failed: %s\n", error.c_str());
        return 0;
    }
    const unsigned int id = texture.id();
    textures_.push_back(std::move(texture));
    return id;
}

unsigned int GLFormatConverter::UploadTextureUI8(const void* data, int w, int h, int channels) {
    GLint internalFormat = (channels == 2) ? GL_RG8UI : GL_RGBA8UI;
    GLenum format = (channels == 2) ? GL_RG_INTEGER : GL_RGBA_INTEGER;
    GlTexture texture;
    std::string error;
    if (!texture.Create(w, h, internalFormat, format, GL_UNSIGNED_BYTE,
                        data, true, &error)) {
        GlLog("GLFormatConverter: texture upload failed: %s\n", error.c_str());
        return 0;
    }
    const unsigned int id = texture.id();
    textures_.push_back(std::move(texture));
    return id;
}

unsigned int GLFormatConverter::UploadTextureUI16(const void* data, int w, int h, int channels) {
    GLint internalFormat = (channels == 2) ? GL_RG16UI : GL_RGBA16UI;
    GLenum format = (channels == 2) ? GL_RG_INTEGER : GL_RGBA_INTEGER;
    GlTexture texture;
    std::string error;
    if (!texture.Create(w, h, internalFormat, format, GL_UNSIGNED_SHORT,
                        data, true, &error)) {
        GlLog("GLFormatConverter: texture upload failed: %s\n", error.c_str());
        return 0;
    }
    const unsigned int id = texture.id();
    textures_.push_back(std::move(texture));
    return id;
}

// ============================================================================
// FBO management
// ============================================================================

bool GLFormatConverter::GenerateFBO(int width, int height,
                                    OutputLayout layout) {
    std::string error;
    GLint internalFormat = GL_RGBA8;
    GLenum format = GL_RGBA;
    GLenum type = GL_UNSIGNED_BYTE;
    switch (layout) {
    case OutputLayout::Rgb24:
        internalFormat = GL_RGB8;
        format = GL_RGB;
        break;
    case OutputLayout::Y16:
    case OutputLayout::Uv16:
        internalFormat = GL_RGBA16;
        type = GL_UNSIGNED_SHORT;
        break;
    default:
        break;
    }
    if (!fbo_.EnsureColor(width, height, internalFormat, format, type,
                          &error)) {
        GlLog("GLFormatConverter: FBO setup failed: %s\n", error.c_str());
        return false;
    }
    return true;
}

// ============================================================================
// Color matrix coefficients
//
// Every conv shader resolves limited-range YUV to RGB (or encodes RGB to
// YUV) through vec3 uniforms; the values are injected per draw from the
// matrix selected by GetYuvColorMatrix() (environment variable /
// imageConfig.txt, default BT.601). BT.601 values are identical to the
// constants that used to be hardcoded in the shader sources, so the default
// output is bit-identical to previous releases. Missing uniforms (RGB
// passthrough, Bayer, etc.) are ignored by ShaderLoader::SetVec3.
// ============================================================================

struct YuvMatrixUniforms {
    float kr[3], kg[3], kb[3]; // YUV -> RGB: dot(vec3(Y,U,V), k*)
    float yc[3], uc[3], vc[3]; // RGB -> YUV encode weights
};

static const YuvMatrixUniforms g_yuvMatrixUniforms[YUV_MATRIX_MAX] = {
    // BT.601 (Kr=0.299 Kb=0.114)
    { {1.0f, 0.0f, 1.402f}, {1.0f, -0.344f, -0.714f}, {1.0f, 1.772f, 0.0f},
      {0.299f, 0.587f, 0.114f},
      {-0.168736f, -0.331264f, 0.5f}, {0.5f, -0.418688f, -0.081312f} },
    // BT.709 (Kr=0.2126 Kb=0.0722)
    { {1.0f, 0.0f, 1.5748f}, {1.0f, -0.1873f, -0.4681f}, {1.0f, 1.8556f, 0.0f},
      {0.2126f, 0.7152f, 0.0722f},
      {-0.114574f, -0.385426f, 0.5f}, {0.5f, -0.454202f, -0.045846f} },
    // BT.2020 (Kr=0.2627 Kb=0.0593)
    { {1.0f, 0.0f, 1.4746f}, {1.0f, -0.1646f, -0.5714f}, {1.0f, 1.8814f, 0.0f},
      {0.2627f, 0.6780f, 0.0593f},
      {-0.139634f, -0.360353f, 0.5f}, {0.5f, -0.459733f, -0.040214f} },
};

static void SetColorMatrixUniforms(const ShaderLoader& shader) {
    const YuvMatrixUniforms& m =
        g_yuvMatrixUniforms[GetYuvColorMatrix()];
    shader.SetVec3("uYuvKr", m.kr[0], m.kr[1], m.kr[2]);
    shader.SetVec3("uYuvKg", m.kg[0], m.kg[1], m.kg[2]);
    shader.SetVec3("uYuvKb", m.kb[0], m.kb[1], m.kb[2]);
    shader.SetVec3("uYuvYc", m.yc[0], m.yc[1], m.yc[2]);
    shader.SetVec3("uYuvUc", m.uc[0], m.uc[1], m.uc[2]);
    shader.SetVec3("uYuvVc", m.vc[0], m.vc[1], m.vc[2]);
}

bool GLFormatConverter::RenderPass(const char* fragShader,
                                   int targetWidth, int targetHeight,
                                   OutputLayout layout,
                                   GLenum readFormat, GLenum readType,
                                   void* readOut, const char* passName) {
    if (textures_.empty()) {
        lastError_ = std::string("no source texture for ") + passName;
        return false;
    }

    if (!GenerateFBO(targetWidth, targetHeight, layout)) {
        lastError_ = std::string("failed to create GPU framebuffer for ")
            + passName;
        return false;
    }

    ShaderLoader shader(default_content, fragShader);
    if (!shader.IsValid()) {
        lastError_ = std::string("failed to compile ") + passName + " shader";
        GlLog("GLFormatConverter: shader compile/link failed for %s\n",
              passName);
        return false;
    }

    if (!GenerateQuad()) {
        lastError_ = "failed to create fullscreen quad";
        return false;
    }

    fbo_.Bind();
    glViewport(0, 0, targetWidth, targetHeight);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    shader.Use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textures_[0].id());
    shader.SetInt("display", 0);
    SetColorMatrixUniforms(shader);

    quad_.Draw();
    dbg_check_gl_error("after draw for YUV output pass");

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, targetWidth, targetHeight, readFormat, readType,
                 readOut);
    dbg_check_gl_error("after glReadPixels() for YUV output");
    return true;
}

bool GLFormatConverter::EncodeRgbToYuv(int width, int height,
                                       unsigned char* out, int dstFormat) {
    switch (dstFormat) {
    case IMAGE_FORMAT_NV12:
        if (!RenderPass(conv_rgb_to_nv12_y_content,
                        width, height, OutputLayout::Y8,
                        GL_RED, GL_UNSIGNED_BYTE, out, "NV12 Y")) {
            return false;
        }
        return RenderPass(conv_rgb_to_nv12_uv_content,
                          width / 2, height / 2, OutputLayout::Uv8,
                          GL_RG, GL_UNSIGNED_BYTE,
                          out + static_cast<size_t>(width) * height,
                          "NV12 UV");
    case IMAGE_FORMAT_P010:
        if (!RenderPass(conv_rgb_to_p010_y_content,
                        width, height, OutputLayout::Y16,
                        GL_RED, GL_UNSIGNED_SHORT, out, "P010 Y")) {
            return false;
        }
        return RenderPass(conv_rgb_to_p010_uv_content,
                          width / 2, height / 2, OutputLayout::Uv16,
                          GL_RG, GL_UNSIGNED_SHORT,
                          out + static_cast<size_t>(width) * height * 2,
                          "P010 UV");
    case IMAGE_FORMAT_YUY2:
        return RenderPass(conv_rgb_to_yuy2_content,
                          width / 2, height, OutputLayout::Yuy2,
                          GL_RGBA, GL_UNSIGNED_BYTE, out, "YUY2");
    default:
        lastError_ = std::string("unsupported YUV destination format: ")
            + MapFormatToString(dstFormat);
        return false;
    }
}

// ============================================================================
// Full-screen quad rendering
// ============================================================================

bool GLFormatConverter::GenerateQuad() {
    std::string error;
    if (!quad_.Create(&error)) {
        GlLog("GLFormatConverter: quad setup failed: %s\n", error.c_str());
        return false;
    }
    return true;
}

// ============================================================================
// Shader selection
//
// Every conv/*_to_rgba.frag shader resolves a source format to RGB in
// frag_col.rgb. Every destination format (RGBA8 / RGB24) reuses the same
// shader set; only the framebuffer format and the glReadPixels format change
// with the requested destination.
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
    case IMAGE_FORMAT_BAYER10_RGGB: return conv_bayer10_rggb_to_rgba_content;
    case IMAGE_FORMAT_BAYER10_GRBG: return conv_bayer10_grbg_to_rgba_content;
    case IMAGE_FORMAT_BAYER10_BGGR: return conv_bayer10_bggr_to_rgba_content;
    case IMAGE_FORMAT_BAYER10_GBRG: return conv_bayer10_gbrg_to_rgba_content;
    case IMAGE_FORMAT_BAYER12_RGGB: return conv_bayer12_rggb_to_rgba_content;
    case IMAGE_FORMAT_BAYER12_GRBG: return conv_bayer12_grbg_to_rgba_content;
    case IMAGE_FORMAT_BAYER12_BGGR: return conv_bayer12_bggr_to_rgba_content;
    case IMAGE_FORMAT_BAYER12_GBRG: return conv_bayer12_gbrg_to_rgba_content;
    case IMAGE_FORMAT_BAYER16_RGGB: return conv_bayer16_rggb_to_rgba_content;
    case IMAGE_FORMAT_BAYER16_GRBG: return conv_bayer16_grbg_to_rgba_content;
    case IMAGE_FORMAT_BAYER16_BGGR: return conv_bayer16_bggr_to_rgba_content;
    case IMAGE_FORMAT_BAYER16_GBRG: return conv_bayer16_gbrg_to_rgba_content;

    default:
        return NULL;
    }
}

// ============================================================================
// Main convert entry point
// ============================================================================

bool GLFormatConverter::Convert(const unsigned char* data, int format,
                                int width, int height,
                                unsigned char* out, int dstFormat) {
    lastError_.clear();
    if (!data || !out || width <= 0 || height <= 0) {
        lastError_ = "invalid format conversion arguments";
        return false;
    }

    // Map the requested destination format onto a render-target layout. YUV
    // destinations use dedicated RGB->YUV encoder shaders; the remaining
    // destinations keep the existing source->RGBA shader path.
    OutputLayout layout = OutputLayout::Rgba;
    bool yuvDestination = false;
    switch (dstFormat) {
    case IMAGE_FORMAT_RGBA:
        layout = OutputLayout::Rgba;
        break;
    case IMAGE_FORMAT_RGB24:
        layout = OutputLayout::Rgb24;
        break;
    case IMAGE_FORMAT_NV12:
    case IMAGE_FORMAT_P010:
    case IMAGE_FORMAT_YUY2:
        yuvDestination = true;
        break;
    default:
        lastError_ = std::string("unsupported destination format: ")
            + MapFormatToString(dstFormat);
        GlLog("GLFormatConverter: %s\n", lastError_.c_str());
        return false;
    }

    if (yuvDestination) {
        if (format != IMAGE_FORMAT_RGBA && format != IMAGE_FORMAT_RGB24) {
            lastError_ = std::string("source format ")
                + MapFormatToString(format)
                + " is not supported for YUV encoding "
                  "(only RGBA/RGB24 are implemented)";
            GlLog("GLFormatConverter: %s\n", lastError_.c_str());
            return false;
        }
        const bool yuy2 = (dstFormat == IMAGE_FORMAT_YUY2);
        const bool badWidth = (width % 2) != 0;
        const bool badHeight = !yuy2 && (height % 2) != 0;
        if (badWidth || badHeight) {
            lastError_ = std::string("invalid dimensions for ")
                + MapFormatToString(dstFormat) + ": width"
                + (badHeight ? " and height" : "") + " must be even";
            GlLog("GLFormatConverter: %s\n", lastError_.c_str());
            return false;
        }
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        lastError_ = "failed to initialize headless OpenGL context";
        GlLog("GLFormatConverter: no headless GL context\n");
        return false;
    }
    GlStateGuard state(4);

    // Perf instrumentation: sequential GPU segments (only one TIME_ELAPSED
    // query may be active at a time).
    GlGpuTimer perfUpload, perfRender, perfRead;

    // === DEBUG: check source data ===
    {
        GlLog("=== GLFormatConverter::Convert() entry ===\n");
        GlLog("  format=%d size=%dx%d\n", format, width, height);
        GlLog("  src[0..15]: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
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
        GlLog("  Y plane all-zero: %s\n", yAllZero ? "YES" : "NO");
        // Check if UV plane is all zeros (only when the buffer really holds one)
        const size_t uvOff = static_cast<size_t>(width) * static_cast<size_t>(height);
        const size_t uvSize = static_cast<size_t>(width / 2) * static_cast<size_t>(height / 2) * 2;
        const bool hasUV = (uvOff + uvSize <= srcBytes);
        bool uvAllZero = true;
        if (hasUV)
            for (size_t i = 0; i < uvSize && uvAllZero; i++)
                if (data[uvOff + i] != 0) uvAllZero = false;
        GlLog("  UV plane all-zero: %s\n", hasUV ? (uvAllZero ? "YES" : "NO") : "N/A");
        int major = 0, minor = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        GlLog("  GL version: %d.%d\n", major, minor);
    }
    // Force a clean fixed-function state for the full-screen quad pass so the
    // conversion result doesn't depend on whatever the caller had enabled.
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_DITHER);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    DeleteTextures();

    // Determine if this is a multi-texture format
    PlaneDesc pd = getPlaneDesc(format, width, height);

    perfUpload.Begin();
    if (pd.count > 0) {
        // --- Multi-texture path ---
        for (int i = 0; i < pd.count; i++) {
            auto& p = pd.planes[i];
            const void* planeData = data + p.offset;
            const unsigned int textureId =
                (p.bpp == 1)
                    ? UploadTexture8(planeData, p.width, p.height, p.channels)
                    : UploadTexture16(planeData, p.width, p.height, p.channels);
            if (textureId == 0) {
                lastError_ = "failed to upload source plane";
                return false;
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
        case IMAGE_FORMAT_BAYER10_RGGB:
        case IMAGE_FORMAT_BAYER10_GRBG:
        case IMAGE_FORMAT_BAYER10_BGGR:
        case IMAGE_FORMAT_BAYER10_GBRG:
        case IMAGE_FORMAT_BAYER12_RGGB:
        case IMAGE_FORMAT_BAYER12_GRBG:
        case IMAGE_FORMAT_BAYER12_BGGR:
        case IMAGE_FORMAT_BAYER12_GBRG:
        case IMAGE_FORMAT_BAYER16_RGGB:
        case IMAGE_FORMAT_BAYER16_GRBG:
        case IMAGE_FORMAT_BAYER16_BGGR:
        case IMAGE_FORMAT_BAYER16_GBRG:
        case IMAGE_FORMAT_Y16:
            UploadTexture16(data, width, height, 1);
            break;
        default:
            lastError_ = "unsupported source format";
            GlLog("GLFormatConverter: unsupported format %d \n", format);
            return false;
        }
        if (textures_.empty()) {
            lastError_ = "failed to upload source texture";
            return false;
        }
    }
    perfUpload.End();

    if (yuvDestination) {
        perfRender.Begin();
        const bool ok = EncodeRgbToYuv(width, height, out, dstFormat);
        perfRender.End();
        ReportGpuTimer("gl.upload", perfUpload);
        ReportGpuTimer("gl.render", perfRender);
        DeleteTextures();
        return ok;
    }

    // Select shader
    const char* fragShader = selectShaderName(format);
    if (!fragShader) {
        lastError_ = "no conversion shader for source format";
        GlLog("GLFormatConverter: no shader for format %d \n", format);
        return false;
    }

    perfRender.Begin();
    // Ensure FBO
    if (!GenerateFBO(width, height, layout)) {
        lastError_ = "failed to create GPU framebuffer";
        return false;
    }
    
    ShaderLoader shader(default_content, fragShader);
    if (!shader.IsValid()) {
        lastError_ = "failed to compile format conversion shader";
        GlLog("GLFormatConverter: shader compile/link failed for format %d\n",
              format);
        return false;
    }

    // Draw
    if (!GenerateQuad()) {
        lastError_ = "failed to create fullscreen quad";
        return false;
    }
    // Render to FBO
    fbo_.Bind();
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
            glBindTexture(GL_TEXTURE_2D, textures_[i].id());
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
        glBindTexture(GL_TEXTURE_2D, textures_[0].id());
        shader.SetInt("display", 0);
    }

    // Set resolution uniform (used by some shaders)
    shader.SetVec2("res", (float)width, (float)height);
    SetColorMatrixUniforms(shader);

    quad_.Draw();
    perfRender.End();

    // Read back FBO result. Force tightly-packed rows so non-multiple-of-4
    // widths work for both RGBA (4 B/px) and RGB24 (3 B/px) targets.
    perfRead.Begin();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height,
                 (layout == OutputLayout::Rgb24) ? GL_RGB : GL_RGBA,
                 GL_UNSIGNED_BYTE, out);
    dbg_check_gl_error("after glReadPixels()");
    perfRead.End();

    // glReadPixels is synchronous: all segment queries are resolvable now.
    ReportGpuTimer("gl.upload", perfUpload);
    ReportGpuTimer("gl.render", perfRender);
    ReportGpuTimer("gl.readback", perfRead);

    // Free input plane textures so repeated calls don't accumulate GPU memory.
    DeleteTextures();
    return true;
}

} // namespace

namespace {

thread_local std::string g_formatLastError;

} // namespace

const char* GlFormatLastError(void)
{
    return g_formatLastError.c_str();
}

size_t GlFormatConvertOutputSize(int width, int height, int dstFormat)
{
    if (width <= 0 || height <= 0)
        return 0;
    const size_t pixels =
        static_cast<size_t>(width) * static_cast<size_t>(height);
    switch (dstFormat) {
    case IMAGE_FORMAT_RGBA:
        return pixels * 4;
    case IMAGE_FORMAT_RGB24:
        return pixels * 3;
    case IMAGE_FORMAT_NV12:
        if ((width % 2) != 0 || (height % 2) != 0)
            return 0;
        return pixels + pixels / 2;
    case IMAGE_FORMAT_P010:
        if ((width % 2) != 0 || (height % 2) != 0)
            return 0;
        return pixels * 3;
    case IMAGE_FORMAT_YUY2:
        if ((width % 2) != 0)
            return 0;
        return pixels * 2;
    default:
        return 0;
    }
}

bool GlFormatConvertSupported(int srcFormat, int dstFormat)
{
    if (!GlGpuEnabled())
        return false;
    if (dstFormat == IMAGE_FORMAT_NV12 || dstFormat == IMAGE_FORMAT_P010 ||
        dstFormat == IMAGE_FORMAT_YUY2) {
        return srcFormat == IMAGE_FORMAT_RGBA ||
               srcFormat == IMAGE_FORMAT_RGB24;
    }
    if (dstFormat != IMAGE_FORMAT_RGBA && dstFormat != IMAGE_FORMAT_RGB24)
        return false;
    return selectShaderName(srcFormat) != nullptr;
}

int GlFormatConvert(const unsigned char* src, int srcFormat,
                    int width, int height,
                    unsigned char* dst, int dstFormat)
{
    if (!GlGpuEnabled()) {
        g_formatLastError = "GPU acceleration is disabled";
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        g_formatLastError = "invalid format conversion arguments";
        return -1;
    }

    GLFormatConverter converter;
    if (!converter.Convert(src, srcFormat, width, height, dst, dstFormat)) {
        g_formatLastError = converter.LastError();
        if (g_formatLastError.empty()) {
            char message[192];
            std::snprintf(message, sizeof(message),
                          "format conversion failed (src=%s, dst=%s, %dx%d)",
                          MapFormatToString(srcFormat).c_str(),
                          MapFormatToString(dstFormat).c_str(),
                          width, height);
            g_formatLastError = message;
        }
        return -1;
    }

    g_formatLastError.clear();
    return 0;
}

} // namespace ImageGL
