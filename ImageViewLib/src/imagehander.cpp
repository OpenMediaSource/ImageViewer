#include "imagehander.h"

ImageHander::ImageHander(ImgFormat format)
{
    if(format>=IMAGE_FORMAT_YUV && format<=IMAGE_FORMAT_411R)
        imageHander=std::make_shared<ImageHander>(new YUVProcess());
    else if(format>=IMAGE_FORMAT_RGBA && format<=IMAGE_FORMAT_AB30)
        imageHander=std::make_shared<ImageHander>(new YUVProcess());
    else if(format>=IMAGE_FORMAT_Y16 && format<=IMAGE_FORMAT_Y800)
        imageHander=std::make_shared<ImageHander>(new YUVProcess());
    else
        std::cout<<"format not supported"<<std::endl;
}
void ImageHander::ProcessImage(ProcessParamsBuffer ppBuffer)
{

}
