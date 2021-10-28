#include "imagehander.h"
#include "imageprocess.h"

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

    if(ppBuffer.flag & IMAGE_PROCESS_TRANFER)
    {
        TransferParamsBuffer buffer;
        buffer.srcData=ppBuffer.srcData;
        buffer.srcFormat=ppBuffer.srcFormat;
        buffer.width=ppBuffer.srcWidth;
        buffer.height=ppBuffer.srcHeight;
        buffer.dstData=ppBuffer.dstData;
        buffer.dstFormat=ppBuffer.dstFormat;
        imageOps->transferImage(buffer);
    }
    if(ppBuffer.flag & IMAGE_PROCESS_SCALE )
    {
        ScaleParamsBuffer buffer;
        buffer.srcData=ppBuffer.srcData;
        buffer.srcWidth=ppBuffer.srcWidth;
        buffer.srcHeight=ppBuffer.srcHeight;
        buffer.format=ppBuffer.srcFormat;
        buffer.dstData=ppBuffer.dstData;
        buffer.dstWidth=ppBuffer.dstWidth;
        buffer.dstHeight=ppBuffer.dstHeight;
        imageOps->scaleImage(buffer);
    }
    if(ppBuffer.flag & IMAGE_PROCESS_ROTATE )
    {
        RotateParamsBuffer buffer;
        buffer.srcData=ppBuffer.srcData;
        buffer.width=ppBuffer.srcWidth;
        buffer.height=ppBuffer.srcHeight;
        buffer.format=ppBuffer.srcFormat;
        buffer.dstData=ppBuffer.dstData;
        buffer.rotation=ppBuffer.rotation;
        imageOps->rotateImage(buffer);
    }
    if(ppBuffer.flag & IMAGE_PROCESS_DENOISE)
    {
        DenoiseParamsBuffer buffer;
        buffer.srcData=ppBuffer.srcData;
        buffer.width=ppBuffer.srcWidth;
        buffer.height=ppBuffer.srcHeight;
        buffer.format=ppBuffer.srcFormat;
        buffer.dstData=ppBuffer.dstData;
        buffer.denoiseFactor=ppBuffer.denoiseFactor;
        imageOps->denoiseImage(buffer);
    }
    if(ppBuffer.flag & IMAGE_PROCESS_SHARPEN)
    {
        SharpenParamsBuffer buffer;
        buffer.srcData=ppBuffer.srcData;
        buffer.width=ppBuffer.srcWidth;
        buffer.height=ppBuffer.srcHeight;
        buffer.format=ppBuffer.srcFormat;
        buffer.dstData=ppBuffer.dstData;
        buffer.sharpenFactor=ppBuffer.sharpenFactor;
        imageOps->sharpenImage(buffer);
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
