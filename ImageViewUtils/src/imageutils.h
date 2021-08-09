#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H
#include "imageprocess.h"
#include "log.h"
#include <memory>

class ImageUtils
{
public:
    ImageUtils();
    unsigned int CaculateImageSize(unsigned int width,unsigned int height,ImgFormat format);
private:
    std::shared_ptr<Log> log;
};

#endif // IMAGEUTILS_H
