#include "imagehander.h"
#include "imageprocess.h"
#include "imagetrace.h"
#include "rgbprocess.h"
#include "yuvprocess.h"
#include "grayprocess.h"
#include "rawprocess.h"

ImageHander::ImageHander()
{
}
ImageHander::~ImageHander()
{

}
int ImageHander::ProcessImage(ProcessParamsBuffer ppBuffer)
{
    int ret = 0;
    if (ppBuffer.processType & IMAGE_PROCESS_TRANFER)
    {
        ImgFormat format = ppBuffer.transBuffer.srcFormat;
        std::shared_ptr<ImageOperations> imageOps=NULL;
        if (isYUVFormat(format))
            imageOps = std::make_shared<YUVProcess>();
        else if (isRGBFormat(format))
            imageOps = std::make_shared<RGBProcess>();
        else if (isGRAYFormat(format))
            imageOps = std::make_shared<GrayProcess>();
        else if (isRAWFormat(format))
            imageOps = std::make_shared<RawProcess>();
        else
            std::cout << format << " format not supported" << std::endl;
        ret = imageOps->transferImage(ppBuffer.transBuffer);
    }
    if (ppBuffer.processType & IMAGE_PROCESS_SCALE)
    {
        ImgFormat format = ppBuffer.scaleBuffer.srcFormat;
        std::shared_ptr<ImageOperations> imageOps=NULL;
        if (isYUVFormat(format))
            imageOps = std::make_shared<YUVProcess>();
        else if (isRGBFormat(format))
            imageOps = std::make_shared<RGBProcess>();
        else if (isGRAYFormat(format))
            imageOps = std::make_shared<GrayProcess>();
        else if (isRAWFormat(format))
            imageOps = std::make_shared<RawProcess>();
        else
        {
            std::cout << format << " format not supported" << std::endl;
            return -1;
        }
        ret = imageOps->scaleImage(ppBuffer.scaleBuffer);
    }
    if (ppBuffer.processType & IMAGE_PROCESS_ROTATE)
    {
        ImgFormat format = ppBuffer.rotateBuffer.srcFormat;
        std::shared_ptr<ImageOperations> imageOps=NULL;
        if (isYUVFormat(format))
            imageOps = std::make_shared<YUVProcess>();
        else if (isRGBFormat(format))
            imageOps = std::make_shared<RGBProcess>();
        else if (isGRAYFormat(format))
            imageOps = std::make_shared<GrayProcess>();
        else if (isRAWFormat(format))
            imageOps = std::make_shared<RawProcess>();
        else
        {
            std::cout << format << " format not supported" << std::endl;
            return -1;
        }
        ret = imageOps->rotateImage(ppBuffer.rotateBuffer);
    }
    if (ppBuffer.processType & IMAGE_PROCESS_DENOISE)
    {
        ImgFormat format = ppBuffer.denoiseBuffer.srcFormat;
        std::shared_ptr<ImageOperations> imageOps=NULL;
        if (isYUVFormat(format))
            imageOps = std::make_shared<YUVProcess>();
        else if (isRGBFormat(format))
            imageOps = std::make_shared<RGBProcess>();
        else if (isGRAYFormat(format))
            imageOps = std::make_shared<GrayProcess>();
        else if (isRAWFormat(format))
            imageOps = std::make_shared<RawProcess>();
        else
        {
            std::cout << format << " format not supported" << std::endl;
            return -1;
        }
        ret = imageOps->denoiseImage(ppBuffer.denoiseBuffer);
    }
    if (ppBuffer.processType & IMAGE_PROCESS_SHARPEN)
    {
        ImgFormat format = ppBuffer.sharpenBuffer.srcFormat;
        std::shared_ptr<ImageOperations> imageOps=NULL;
        if (isYUVFormat(format))
            imageOps = std::make_shared<YUVProcess>();
        else if (isRGBFormat(format))
            imageOps = std::make_shared<RGBProcess>();
        else if (isGRAYFormat(format))
            imageOps = std::make_shared<GrayProcess>();
        else if (isRAWFormat(format))
            imageOps = std::make_shared<RawProcess>();
        else
        {
            std::cout << format << " format not supported" << std::endl;
            return -1;
        }
        ret = imageOps->sharpenImage(ppBuffer.sharpenBuffer);
    }
    return ret;
}

__attribute__((constructor)) void init(void) {
    // LOGI("export or set LOG_LEVEL=X to confirm log level");
    char* env=getenv("LOG_LEVEL");
    if(env)
    {
     int level=atoi(env);
     if(level>0)
         set_log_level((LOG_LEVEL)level);
    }
    imageTraceInit();
}

__attribute__((destructor)) void fini(void) {
}
