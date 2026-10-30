#ifndef GLBACKEND_H
#define GLBACKEND_H

namespace ImageGL
{

/**
 * @brief Backend selection shared by the GPU image stages.
 */
typedef enum GlGpuBackend
{
    GL_GPU_BACKEND_AUTO = 0,    /* use the GPU pipeline when available */
    GL_GPU_BACKEND_ANIME4K = 1, /* require the Anime4K GPU pipeline */
    GL_GPU_BACKEND_CPU = 2      /* never use the GPU pipeline */
} GlGpuBackend;

} // namespace ImageGL

#endif // GLBACKEND_H
