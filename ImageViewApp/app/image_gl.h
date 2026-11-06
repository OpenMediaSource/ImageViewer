#ifndef IMAGEVIEW_APP_IMAGE_GL_H
#define IMAGEVIEW_APP_IMAGE_GL_H

#include <vector>

#include "imgui_impl_opengl3_loader.h"   // GLuint / GL_* enums

namespace Image { class Mat; }

namespace Application
{
    // ------------------------------------------------------------------------
    // OpenGL texture upload for image buffers.
    //
    // Every glGenTextures / glTexImage2D / glDeleteTextures call used by the
    // image windows (viewer and compare) lives here, so the UI code only has
    // to pass an Image::Mat and remember the returned handle. All functions
    // must be called on the thread that owns the OpenGL context (the
    // main/render thread).
    // ------------------------------------------------------------------------
    namespace GLTexture
    {
        // Upload a CV_8U image (1, 3 or 4 channels) as a GL texture.
        //   textureId    - 0 creates a new texture, otherwise it is re-uploaded.
        //   grayScratch  - optional caller-owned buffer used to expand 1-channel
        //                  input to RGBA for the GPU upload only. Pass nullptr
        //                  when only the texture is needed (1-channel input is
        //                  then refused).
        //   outDataPtr   - optional; receives the CPU-side decoded pixel pointer
        //                  (always points into `image`, so 1-channel gray stays
        //                  1 byte per pixel and matches ImageContext::channels).
        // Non-contiguous Mats (ROI views) are uploaded with an explicit
        // GL_UNPACK_ROW_LENGTH; the caller's unpack state is saved and restored.
        // Returns the texture id (unchanged when the image cannot be uploaded:
        // empty, non-8U depth, or a channel count other than 1/3/4). The
        // texture is left unbound on return.
        GLuint UploadImage(const Image::Mat& image, GLuint textureId,
            std::vector<unsigned char>* grayScratch, unsigned char** outDataPtr);

        // Upload the 320x240 checkerboard placeholder shown while an image is
        // loading or after a load failure. Returns the texture id. Reuses an
        // existing texture instead of re-uploading it on every frame.
        GLuint UploadDefault(GLuint textureId, unsigned char** outDataPtr);

        // Delete a GL texture handle (no-op for 0) and reset it to 0.
        void Delete(GLuint& textureId);
    }
}

#endif
