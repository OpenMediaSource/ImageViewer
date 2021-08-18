#include "imagehander.h"
#include "imageprocess.h"

ImageHander::ImageHander(ImgFormat format)
{
    if(format>=IMAGE_FORMAT_YUV && format<=IMAGE_FORMAT_411R)
        imageOps=std::make_shared<ImageOperations>(new YUVProcess);
    else if(format>=IMAGE_FORMAT_RGBA && format<=IMAGE_FORMAT_AB30)
        imageOps=std::make_shared<ImageOperations>(new RGBProcess);
    else if(format>=IMAGE_FORMAT_Y16 && format<=IMAGE_FORMAT_Y800)
        imageOps=std::make_shared<ImageOperations>(new GrayProcess);
    else
        std::cout<<"format not supported"<<std::endl;
}
void ImageHander::ProcessImage(ProcessParamsBuffer ppBuffer)
{

    if(ppBuffer.flag & IMAGE_PROCESS_TRANFER )
    {
        TransferParamsBuffer buffer;
        buffer.srcdata=ppBuffer.srcData;
        buffer.srcFormat=ppBuffer.srcFormat;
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
