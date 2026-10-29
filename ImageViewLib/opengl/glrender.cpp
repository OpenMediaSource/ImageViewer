#include "glrender.h"

#include <sstream>
#include <utility>

namespace {

void SetError(std::string* error, const char* message)
{
    if (error != nullptr) {
        *error = message;
    }
}

void SetGlError(std::string* error, const char* message, GLenum code)
{
    if (error != nullptr) {
        std::ostringstream stream;
        stream << message << " (0x" << std::hex << code << ")";
        *error = stream.str();
    }
}

} // namespace

GlStateGuard::GlStateGuard(GLint unitCount)
{
    if (unitCount < 1) {
        unitCount = 1;
    }

    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo_);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo_);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program_);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao_);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuffer_);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackPbo_);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &packPbo_);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture_);
    glGetIntegerv(GL_VIEWPORT, viewport_);
    glGetIntegerv(GL_READ_BUFFER, &readBuffer_);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpackAlignment_);
    glGetIntegerv(GL_PACK_ALIGNMENT, &packAlignment_);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &unpackRowLength_);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &unpackSkipRows_);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &unpackSkipPixels_);
    glGetIntegerv(GL_UNPACK_IMAGE_HEIGHT, &unpackImageHeight_);
    glGetIntegerv(GL_UNPACK_SKIP_IMAGES, &unpackSkipImages_);
    glGetIntegerv(GL_PACK_ROW_LENGTH, &packRowLength_);
    glGetIntegerv(GL_PACK_SKIP_ROWS, &packSkipRows_);
    glGetIntegerv(GL_PACK_SKIP_PIXELS, &packSkipPixels_);
    glGetIntegerv(GL_PACK_IMAGE_HEIGHT, &packImageHeight_);
    glGetIntegerv(GL_PACK_SKIP_IMAGES, &packSkipImages_);
    glGetBooleanv(GL_COLOR_WRITEMASK, colorMask_);
    glGetIntegerv(GL_POLYGON_MODE, polygonMode_);

    textures_.resize(static_cast<size_t>(unitCount));
    samplers_.resize(static_cast<size_t>(unitCount));
    for (GLint unit = 0; unit < unitCount; ++unit) {
        glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
        glGetIntegerv(GL_TEXTURE_BINDING_2D,
                      &textures_[static_cast<size_t>(unit)]);
        glGetIntegerv(GL_SAMPLER_BINDING,
                      &samplers_[static_cast<size_t>(unit)]);
    }
    glActiveTexture(static_cast<GLenum>(activeTexture_));

    srgb_ = glIsEnabled(GL_FRAMEBUFFER_SRGB);
    blend_ = glIsEnabled(GL_BLEND);
    depth_ = glIsEnabled(GL_DEPTH_TEST);
    scissor_ = glIsEnabled(GL_SCISSOR_TEST);
    cull_ = glIsEnabled(GL_CULL_FACE);
    stencil_ = glIsEnabled(GL_STENCIL_TEST);
    rasterizerDiscard_ = glIsEnabled(GL_RASTERIZER_DISCARD);
    colorLogic_ = glIsEnabled(GL_COLOR_LOGIC_OP);
    dither_ = glIsEnabled(GL_DITHER);
}

GlStateGuard::~GlStateGuard()
{
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo_));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo_));
    glReadBuffer(static_cast<GLenum>(readBuffer_));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(arrayBuffer_));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpackPbo_));
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(packPbo_));

    glPixelStorei(GL_UNPACK_ALIGNMENT, unpackAlignment_);
    glPixelStorei(GL_PACK_ALIGNMENT, packAlignment_);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, unpackRowLength_);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, unpackSkipRows_);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, unpackSkipPixels_);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, unpackImageHeight_);
    glPixelStorei(GL_UNPACK_SKIP_IMAGES, unpackSkipImages_);
    glPixelStorei(GL_PACK_ROW_LENGTH, packRowLength_);
    glPixelStorei(GL_PACK_SKIP_ROWS, packSkipRows_);
    glPixelStorei(GL_PACK_SKIP_PIXELS, packSkipPixels_);
    glPixelStorei(GL_PACK_IMAGE_HEIGHT, packImageHeight_);
    glPixelStorei(GL_PACK_SKIP_IMAGES, packSkipImages_);

    glUseProgram(static_cast<GLuint>(program_));
    glBindVertexArray(static_cast<GLuint>(vao_));
    glViewport(viewport_[0], viewport_[1], viewport_[2], viewport_[3]);
    for (size_t unit = 0; unit < textures_.size(); ++unit) {
        glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textures_[unit]));
        glBindSampler(static_cast<GLuint>(unit),
                      static_cast<GLuint>(samplers_[unit]));
    }
    glActiveTexture(static_cast<GLenum>(activeTexture_));

    glColorMask(colorMask_[0], colorMask_[1], colorMask_[2], colorMask_[3]);
    // Core profile only accepts GL_FRONT_AND_BACK; passing GL_FRONT/GL_BACK
    // raises GL_INVALID_ENUM and leaves it pending for the next GL call.
    if (polygonMode_[0] == polygonMode_[1]) {
        glPolygonMode(GL_FRONT_AND_BACK,
                      static_cast<GLenum>(polygonMode_[0]));
    } else {
        glPolygonMode(GL_FRONT, static_cast<GLenum>(polygonMode_[0]));
        glPolygonMode(GL_BACK, static_cast<GLenum>(polygonMode_[1]));
    }

    if (srgb_) glEnable(GL_FRAMEBUFFER_SRGB); else glDisable(GL_FRAMEBUFFER_SRGB);
    if (blend_) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (depth_) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (scissor_) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (cull_) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    if (stencil_) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
    if (rasterizerDiscard_) glEnable(GL_RASTERIZER_DISCARD); else glDisable(GL_RASTERIZER_DISCARD);
    if (colorLogic_) glEnable(GL_COLOR_LOGIC_OP); else glDisable(GL_COLOR_LOGIC_OP);
    if (dither_) glEnable(GL_DITHER); else glDisable(GL_DITHER);
}

GlTexture::~GlTexture()
{
    Reset();
}

GlTexture::GlTexture(GlTexture&& other) noexcept
    : id_(other.id_),
      width_(other.width_),
      height_(other.height_)
{
    other.id_ = 0;
    other.width_ = 0;
    other.height_ = 0;
}

GlTexture& GlTexture::operator=(GlTexture&& other) noexcept
{
    if (this != &other) {
        Reset();
        id_ = other.id_;
        width_ = other.width_;
        height_ = other.height_;
        other.id_ = 0;
        other.width_ = 0;
        other.height_ = 0;
    }
    return *this;
}

bool GlTexture::Create(int width, int height, GLint internalFormat,
                       GLenum format, GLenum type, const void* data,
                       bool nearest, std::string* error)
{
    Reset();
    if (width <= 0 || height <= 0) {
        SetError(error, "invalid texture dimensions");
        return false;
    }

    // A pending error from an earlier GL call would otherwise be attributed to
    // this upload and make a perfectly valid texture look like a failure.
    while (glGetError() != GL_NO_ERROR) {}

    glGenTextures(1, &id_);
    if (id_ == 0) {
        SetError(error, "glGenTextures failed");
        return false;
    }

    glBindTexture(GL_TEXTURE_2D, id_);
    const GLint filter = nearest ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLint oldAlign = 4;
    GLint oldRowLength = 0;
    GLint oldSkipRows = 0;
    GLint oldSkipPixels = 0;
    GLint oldImageHeight = 0;
    GLint oldSkipImages = 0;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &oldAlign);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &oldRowLength);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &oldSkipRows);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &oldSkipPixels);
    glGetIntegerv(GL_UNPACK_IMAGE_HEIGHT, &oldImageHeight);
    glGetIntegerv(GL_UNPACK_SKIP_IMAGES, &oldSkipImages);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 0);
    glPixelStorei(GL_UNPACK_SKIP_IMAGES, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0,
                 format, type, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, oldAlign);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, oldRowLength);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, oldSkipRows);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, oldSkipPixels);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, oldImageHeight);
    glPixelStorei(GL_UNPACK_SKIP_IMAGES, oldSkipImages);
    glBindTexture(GL_TEXTURE_2D, 0);

    const GLenum code = glGetError();
    if (code != GL_NO_ERROR) {
        SetGlError(error, "texture upload failed", code);
        Reset();
        return false;
    }

    width_ = width;
    height_ = height;
    return true;
}

void GlTexture::Reset()
{
    if (id_ != 0) {
        glDeleteTextures(1, &id_);
        id_ = 0;
    }
    width_ = 0;
    height_ = 0;
}

void GlTexture::Bind(GLenum target) const
{
    glBindTexture(target, id_);
}

GlFramebuffer::~GlFramebuffer()
{
    if (id_ != 0) {
        glDeleteFramebuffers(1, &id_);
    }
    ResetColor();
}

GlFramebuffer::GlFramebuffer(GlFramebuffer&& other) noexcept
    : id_(other.id_),
      colorTexture_(other.colorTexture_),
      width_(other.width_),
      height_(other.height_)
{
    other.id_ = 0;
    other.colorTexture_ = 0;
    other.width_ = 0;
    other.height_ = 0;
}

GlFramebuffer& GlFramebuffer::operator=(GlFramebuffer&& other) noexcept
{
    if (this != &other) {
        if (id_ != 0) {
            glDeleteFramebuffers(1, &id_);
        }
        ResetColor();
        id_ = other.id_;
        colorTexture_ = other.colorTexture_;
        width_ = other.width_;
        height_ = other.height_;
        other.id_ = 0;
        other.colorTexture_ = 0;
        other.width_ = 0;
        other.height_ = 0;
    }
    return *this;
}

bool GlFramebuffer::Create(std::string* error)
{
    if (id_ != 0) {
        return true;
    }
    glGenFramebuffers(1, &id_);
    if (id_ == 0) {
        SetError(error, "glGenFramebuffers failed");
        return false;
    }
    return true;
}

bool GlFramebuffer::EnsureColor(int width, int height, GLint internalFormat,
                                GLenum format, GLenum type, std::string* error)
{
    if (width <= 0 || height <= 0) {
        SetError(error, "invalid framebuffer dimensions");
        return false;
    }
    if (!Create(error)) {
        return false;
    }
    if (colorTexture_ != 0 && width_ == width && height_ == height) {
        return true;
    }

    ResetColor();
    glGenTextures(1, &colorTexture_);
    if (colorTexture_ == 0) {
        SetError(error, "failed to create framebuffer texture");
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, colorTexture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0,
                 format, type, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, id_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, colorTexture_, 0);
    if (!Check(error)) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        ResetColor();
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    width_ = width;
    height_ = height;
    return true;
}

bool GlFramebuffer::Attach(GLuint texture, std::string* error)
{
    if (!Create(error)) {
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, id_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, texture, 0);
    if (!Check(error)) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    return true;
}

bool GlFramebuffer::Check(std::string* error) const
{
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        if (error != nullptr) {
            std::ostringstream stream;
            stream << "incomplete framebuffer (0x" << std::hex << status << ")";
            *error = stream.str();
        }
        return false;
    }
    return true;
}

void GlFramebuffer::Bind(GLenum target) const
{
    glBindFramebuffer(target, id_);
}

void GlFramebuffer::ResetColor()
{
    if (colorTexture_ != 0) {
        glDeleteTextures(1, &colorTexture_);
        colorTexture_ = 0;
    }
    width_ = 0;
    height_ = 0;
}

GlFullscreenQuad::~GlFullscreenQuad()
{
    Reset();
}

GlFullscreenQuad::GlFullscreenQuad(GlFullscreenQuad&& other) noexcept
    : vao_(other.vao_),
      vbo_(other.vbo_),
      ebo_(other.ebo_)
{
    other.vao_ = 0;
    other.vbo_ = 0;
    other.ebo_ = 0;
}

GlFullscreenQuad& GlFullscreenQuad::operator=(GlFullscreenQuad&& other) noexcept
{
    if (this != &other) {
        Reset();
        vao_ = other.vao_;
        vbo_ = other.vbo_;
        ebo_ = other.ebo_;
        other.vao_ = 0;
        other.vbo_ = 0;
        other.ebo_ = 0;
    }
    return *this;
}

bool GlFullscreenQuad::Create(std::string* error)
{
    if (vao_ != 0 && vbo_ != 0 && ebo_ != 0) {
        return true;
    }

    const float vertices[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f
    };
    const unsigned int indices[] = { 0, 1, 2, 0, 2, 3 };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);
    if (vao_ == 0 || vbo_ == 0 || ebo_ == 0) {
        Reset();
        SetError(error, "failed to create fullscreen quad objects");
        return false;
    }

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices,
                 GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE,
                          4 * static_cast<GLsizei>(sizeof(float)),
                          reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE,
                          4 * static_cast<GLsizei>(sizeof(float)),
                          reinterpret_cast<const void*>(2 * sizeof(float)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    const GLenum code = glGetError();
    if (code != GL_NO_ERROR) {
        SetGlError(error, "failed to initialize fullscreen quad", code);
        Reset();
        return false;
    }
    return true;
}

void GlFullscreenQuad::Draw() const
{
    if (vao_ == 0) {
        return;
    }
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void GlFullscreenQuad::Reset()
{
    if (ebo_ != 0) {
        glDeleteBuffers(1, &ebo_);
        ebo_ = 0;
    }
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
}
