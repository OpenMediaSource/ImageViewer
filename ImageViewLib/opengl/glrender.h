#ifndef GLRENDER_H

// INTERNAL: library-internal, not part of the public API.
#define GLRENDER_H

#include <glad/glad.h>

#include <string>
#include <vector>

/**
 * @brief Save and restore the GL state touched by offscreen render passes.
 *
 * The guard is intentionally conservative: it restores framebuffer bindings,
 * pixel-store state, programs, VAOs, texture/sampler bindings, viewport,
 * color mask, polygon mode and the pipeline enable bits used by the
 * conversion/scaling code.
 */
class GlStateGuard
{
public:
    explicit GlStateGuard(GLint unitCount);
    ~GlStateGuard();

    GlStateGuard(const GlStateGuard&) = delete;
    GlStateGuard& operator=(const GlStateGuard&) = delete;

private:
    GLint drawFbo_ = 0;
    GLint readFbo_ = 0;
    GLint program_ = 0;
    GLint vao_ = 0;
    GLint arrayBuffer_ = 0;
    GLint unpackPbo_ = 0;
    GLint packPbo_ = 0;
    GLint activeTexture_ = GL_TEXTURE0;
    std::vector<GLint> textures_;
    std::vector<GLint> samplers_;
    GLint viewport_[4] = { 0, 0, 0, 0 };
    GLint readBuffer_ = GL_BACK;
    GLint unpackAlignment_ = 4;
    GLint packAlignment_ = 4;
    GLint unpackRowLength_ = 0;
    GLint unpackSkipRows_ = 0;
    GLint unpackSkipPixels_ = 0;
    GLint unpackImageHeight_ = 0;
    GLint unpackSkipImages_ = 0;
    GLint packRowLength_ = 0;
    GLint packSkipRows_ = 0;
    GLint packSkipPixels_ = 0;
    GLint packImageHeight_ = 0;
    GLint packSkipImages_ = 0;
    GLboolean colorMask_[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    GLint polygonMode_[2] = { GL_FILL, GL_FILL };
    GLboolean srgb_ = GL_FALSE;
    GLboolean blend_ = GL_FALSE;
    GLboolean depth_ = GL_FALSE;
    GLboolean scissor_ = GL_FALSE;
    GLboolean cull_ = GL_FALSE;
    GLboolean stencil_ = GL_FALSE;
    GLboolean rasterizerDiscard_ = GL_FALSE;
    GLboolean colorLogic_ = GL_FALSE;
    GLboolean dither_ = GL_FALSE;
};

/**
 * @brief Own a 2D texture and its dimensions.
 */
class GlTexture
{
public:
    GlTexture() = default;
    ~GlTexture();

    GlTexture(GlTexture&& other) noexcept;
    GlTexture& operator=(GlTexture&& other) noexcept;

    GlTexture(const GlTexture&) = delete;
    GlTexture& operator=(const GlTexture&) = delete;

    /**
     * @brief Create a texture and upload optional pixel data.
     *
     * @param nearest Use GL_NEAREST filtering for integer textures.
     */
    bool Create(int width, int height, GLint internalFormat, GLenum format,
                GLenum type, const void* data, bool nearest,
                std::string* error = nullptr);

    void Reset();

    GLuint id() const { return id_; }
    int width() const { return width_; }
    int height() const { return height_; }
    bool valid() const { return id_ != 0; }

    void Bind(GLenum target = GL_TEXTURE_2D) const;

private:
    GLuint id_ = 0;
    int width_ = 0;
    int height_ = 0;
};

/**
 * @brief Framebuffer helper that can own a color texture or attach one.
 */
class GlFramebuffer
{
public:
    GlFramebuffer() = default;
    ~GlFramebuffer();

    GlFramebuffer(GlFramebuffer&& other) noexcept;
    GlFramebuffer& operator=(GlFramebuffer&& other) noexcept;

    GlFramebuffer(const GlFramebuffer&) = delete;
    GlFramebuffer& operator=(const GlFramebuffer&) = delete;

    bool Create(std::string* error = nullptr);
    bool EnsureColor(int width, int height, GLint internalFormat, GLenum format,
                     GLenum type, std::string* error = nullptr);
    bool Attach(GLuint texture, std::string* error = nullptr);
    bool Check(std::string* error = nullptr) const;

    void Bind(GLenum target = GL_FRAMEBUFFER) const;

    GLuint id() const { return id_; }
    GLuint colorTexture() const { return colorTexture_; }
    int width() const { return width_; }
    int height() const { return height_; }
    bool valid() const { return id_ != 0; }

private:
    void ResetColor();

    GLuint id_ = 0;
    GLuint colorTexture_ = 0;
    int width_ = 0;
    int height_ = 0;
};

/**
 * @brief Full-screen quad geometry shared by the render passes.
 */
class GlFullscreenQuad
{
public:
    GlFullscreenQuad() = default;
    ~GlFullscreenQuad();

    GlFullscreenQuad(GlFullscreenQuad&& other) noexcept;
    GlFullscreenQuad& operator=(GlFullscreenQuad&& other) noexcept;

    GlFullscreenQuad(const GlFullscreenQuad&) = delete;
    GlFullscreenQuad& operator=(const GlFullscreenQuad&) = delete;

    bool Create(std::string* error = nullptr);
    void Draw() const;
    void Reset();

    GLuint vao() const { return vao_; }
    bool valid() const { return vao_ != 0; }

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
};

#endif // GLRENDER_H
