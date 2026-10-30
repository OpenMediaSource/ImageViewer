#ifndef IMAGE_PRO_H

// INTERNAL: library-internal, not part of the public API.
#define IMAGE_PRO_H
enum GLImageProType
{
    IMG_PRO_DEFAULT,
    IMG_PRO_DEFAULT_CODE,
    IMG_PRO_CRT,
    IMG_PRO_GAUSSIAN_BLUR,
    IMG_PRO_BLOOM,
    IMG_PRO_GRAYSCALE,
    IMG_PRO_BOX_BLUR,
    IMG_PRO_CONVOLUTION,
    IMG_PRO_NOISE_REMOVER,
    IMG_PRO_RGBA,
    IMG_PRO_CARTOON,
    IMG_PRO_EMBOSS_WHITE,
    IMG_PRO_BUMP,
    IMG_PRO_MOTION_BLUR,
    IMG_PRO_RADIAL_BLUR,
    IMG_PRO_VIGNETTE,
    IMG_PRO_SEPIA,
    IMG_PRO_INVERSION,
    IMG_PRO_FISH_EYE,
    IMG_PRO_BARREL,
    IMG_PRO_ANTI_FISH_EYE,
    IMG_PRO_OUTLINES_WHITE,
    IMG_PRO_COMIC,
    IMG_PRO_SIMPLE_CARTOON,
    IMG_PRO_MONOCHROME_PALETTE,
    IMG_PRO_CGA_PALETTE,
    IMG_PRO_EGA_PALETTE,
    IMG_PRO_VGA_PALETTE
};

struct GLImageProDesc {
    GLImageProType proType;
    const char* desc;
    const char* fragString;
};
/**
 * GLImageProcess only can process RGBA/RGB pixel data_
 */
class GLImageProcess {
public:
    GLImageProcess(unsigned char* d,int w,int h,int c,int type);
    ~GLImageProcess();
    bool ReadPixel(unsigned char* data_);
    void Render();
private:
    void CreateQuad();
    void CreateOffscreenBuffer();
    unsigned int LoadTexture(unsigned char* pixels, int channels);

    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;
    unsigned int ebo_ = 0;
    unsigned int fbo_ = 0;
    unsigned int renderTexture_ = 0;
    unsigned int inputTexture_ = 0;
    unsigned int rbo_ = 0;

    unsigned int width_;
    unsigned int height_;
    unsigned int channels_;
    unsigned char* data_;
    unsigned int proType_;
};

#endif // IMAGE_PRO_H
