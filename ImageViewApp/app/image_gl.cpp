// OpenGL texture upload helpers for the viewer windows.
//
// This file owns every GL texture operation that used to live inline in
// app.cpp: turning an Image::Mat into a GL texture, the checkerboard
// placeholder, and texture deletion. Keeping it separate keeps the UI code
// free of OpenGL plumbing and keeps the glTexImage2D behaviour in one place.

#include "image_gl.h"

#include "image.h"

#include <cstdint>

// The imgui GL3 loader only carries the subset Dear ImGui needs; some format
// enums used for the upload are missing, so provide them if absent.
#ifndef GL_RGB
#define GL_RGB 0x1907
#endif

namespace Application
{
    namespace GLTexture
    {
        GLuint UploadImage(const Image::Mat& image, GLuint textureId,
            std::vector<unsigned char>* grayScratch, unsigned char** outDataPtr)
        {
            if (outDataPtr)
                *outDataPtr = nullptr;
            if (image.Empty() || image.Depth() != Image::CV_8U)
                return textureId;

            const int width = image.Cols();
            const int height = image.Rows();
            const int channels = image.Channels();
            // Only 1/3/4-channel layouts map to a GL upload. Anything else
            // (e.g. a stray 2-channel buffer) would make glTexImage2D read more
            // bytes than the Mat owns, so skip the upload instead.
            if (width <= 0 || height <= 0)
                return textureId;
            if (channels != 1 && channels != 3 && channels != 4)
                return textureId;
            if (channels == 1 && grayScratch == nullptr)
                return textureId;

            // Save the caller's unpack state: ImGui and other users of the
            // shared GL context may have left it non-default.  The image data
            // is byte-packed, so upload with alignment 1 and, for ROI views,
            // an explicit row length (in pixels).
            GLint prevAlignment = 4;
            GLint prevRowLength = 0;
            glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevAlignment);
            glGetIntegerv(GL_UNPACK_ROW_LENGTH, &prevRowLength);

            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH,
                (channels == 1 || image.IsContinuous())
                ? 0
                : static_cast<GLint>(image.Step() / image.ElemSize()));

            if (textureId == 0)
                glGenTextures(1, &textureId);
            glBindTexture(GL_TEXTURE_2D, textureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

            const unsigned char* dataPtr = image.ptr<unsigned char>(0);
            GLint internalFormat = GL_RGBA;
            GLint format = GL_RGBA;
            if (channels == 3)
            {
                internalFormat = GL_RGB;
                format = GL_RGB;
            }
            else if (channels == 1)
            {
                // Expand gray to RGBA so the shader path stays identical to
                // the 4-channel case. The buffer is owned by the caller so it
                // can outlive the upload.  The scratch buffer is tightly
                // packed, hence row length 0 above.
                const size_t requiredSize = (size_t)width * (size_t)height * 4;
                grayScratch->resize(requiredSize);
                for (int i = 0; i < height; ++i)
                {
                    for (int j = 0; j < width; ++j)
                    {
                        // Mat::At(row, col): i is the row, j is the column.
                        const unsigned char val = image.At<unsigned char>(i, j);
                        unsigned char* px =
                            &(*grayScratch)[((size_t)i * width + j) * 4];
                        px[0] = px[1] = px[2] = val;
                        px[3] = 0xFF;
                    }
                }
                dataPtr = grayScratch->data();
            }

            glTexImage2D(GL_TEXTURE_2D, 0, internalFormat,
                (GLsizei)width, (GLsizei)height, 0,
                format, GL_UNSIGNED_BYTE, dataPtr);
            glBindTexture(GL_TEXTURE_2D, 0);

            glPixelStorei(GL_UNPACK_ROW_LENGTH, prevRowLength);
            glPixelStorei(GL_UNPACK_ALIGNMENT, prevAlignment);

            if (outDataPtr)
            {
                // The CPU-side pointer must describe the decoded pixels (1 byte
                // per pixel for gray), not the RGBA scratch used only for the
                // GPU upload, so the inspector and hex view stay consistent with
                // ImageContext::channels.
                *outDataPtr = const_cast<unsigned char*>(image.ptr<unsigned char>(0));
            }
            return textureId;
        }

        GLuint UploadDefault(GLuint textureId, unsigned char** outDataPtr)
        {
            const size_t width = 320, height = 240;

            // The checkerboard is constant, so build it once.
            static std::vector<uint8_t> data;
            if (data.empty())
            {
                data.resize(width * height * 4);
                const size_t checkerSize = 20;
                for (size_t y = 0; y < height; ++y)
                {
                    uint8_t* row = &data[y * width * 4];
                    for (size_t x = 0; x < width; ++x)
                    {
                        const bool isWhite =
                            ((x / checkerSize) % 2) == ((y / checkerSize) % 2);
                        row[x * 4 + 0] = isWhite ? 200 : 50;
                        row[x * 4 + 1] = isWhite ? 200 : 50;
                        row[x * 4 + 2] = isWhite ? 200 : 50;
                        row[x * 4 + 3] = 255;
                    }
                }
            }

            if (outDataPtr)
                *outDataPtr = data.data();

            // The placeholder is constant: keep using the existing texture
            // instead of re-uploading it every frame while a load is pending.
            if (textureId != 0)
                return textureId;

            glGenTextures(1, &textureId);
            glBindTexture(GL_TEXTURE_2D, textureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                (GLsizei)width, (GLsizei)height, 0,
                GL_RGBA, GL_UNSIGNED_BYTE, data.data());
            glBindTexture(GL_TEXTURE_2D, 0);

            return textureId;
        }

        void Delete(GLuint& textureId)
        {
            if (textureId != 0)
            {
                glDeleteTextures(1, &textureId);
                textureId = 0;
            }
        }
    }
}
