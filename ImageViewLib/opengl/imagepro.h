#ifndef IMAGE_PRO_H
#define IMAGE_PRO_H
typedef enum _GLImageProType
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
}GLImageProType;

typedef struct {
    GLImageProType proType;
    const char* desc;
    const char* fragString;
} GLImageProDesc;
/**
 * GLImageProcess only can process RGBA/RGB pixel data
 */
class GLImageProcess {
public:
    GLImageProcess(unsigned char* data,int w,int h,int c,int type);
    ~GLImageProcess();
    bool readPixel(unsigned char* data);
    void render();
private:
    void createQuad();
    void createOffScreenBuffer();
    unsigned int loadTexture(unsigned char* data, int channels);

    unsigned int VAO = 0;
    unsigned int VBO = 0;
    unsigned int EBO = 0;
    unsigned int fbo = 0;
    unsigned int renderTexture = 0;
    unsigned int inputTexture = 0;
    unsigned int rbo = 0;

    unsigned int width;
    unsigned int height;
    unsigned int channles;
    unsigned char* data;
    unsigned int proType;
};

#endif // IMAGE_PRO_H
