#include "imagehander.h"
#include "imageprocess.h"
#include "imagetrace.h"
#include "rgbprocess.h"
#include "yuvprocess.h"
#include "grayprocess.h"

ImageHander::ImageHander(ImgFormat format)
{
    if(format>=IMAGE_FORMAT_YUV && format<=IMAGE_FORMAT_411R)
        imageOps=std::make_shared<YUVProcess>();
    else if(format>=IMAGE_FORMAT_RGBA && format<=IMAGE_FORMAT_AB30)
        imageOps=std::make_shared<RGBProcess>();
    else if(format>=IMAGE_FORMAT_Y16 && format<=IMAGE_FORMAT_Y800)
        imageOps=std::make_shared<GrayProcess>();
    else
        std::cout<<"format not supported"<<std::endl;
}
ImageHander::~ImageHander()
{

}
void ImageHander::ProcessImage(ProcessParamsBuffer ppBuffer)
{

    if(ppBuffer.processType & IMAGE_PROCESS_TRANFER)
    {
        imageOps->transferImage(ppBuffer.transBuffer);
    }
    if(ppBuffer.processType & IMAGE_PROCESS_SCALE )
    {
        imageOps->scaleImage(ppBuffer.scaleBuffer);
    }
    if(ppBuffer.processType & IMAGE_PROCESS_ROTATE )
    {
        imageOps->rotateImage(ppBuffer.rotateBuffer);
    }
    if(ppBuffer.processType & IMAGE_PROCESS_DENOISE)
    {
        imageOps->denoiseImage(ppBuffer.denoiseBuffer);
    }
    if(ppBuffer.processType & IMAGE_PROCESS_SHARPEN)
    {
        imageOps->sharpenImage(ppBuffer.sharpenBuffer);
    }
}


__attribute__((constructor)) void init(void) {
    LOGI("export or set LOG_LEVEL=X to confirm log level");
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
