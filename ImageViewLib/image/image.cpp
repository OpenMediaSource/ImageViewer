#include <math.h>
#include <string.h>
#include <assert.h>
#include "image.h"
#include "imageutils.h"
#include "imagestb.h"
namespace NsImage
{
    Mat ImRead(std::string path, int flags)
    {
        Mat image;
        std::string subfix = getFileExtension(path);
        if (subfix.compare("jpg") == 0 || subfix.compare("jpeg") == 0)
        {
            unsigned char* data=NULL;
            JPEG_INFO_HEADER header={0};
            JpegRead(path.c_str(),data,&header);
        }
        return image;
    }
    void ImWrite(std::string path, Mat image, int flags)
    {

    }
    Mat ImCopy(Mat image) {
        Mat img;
        return img;
    }
    Mat ImClip(Mat image, Rect rect) {
        Mat img;
        return img;
    }
    Mat ImFlip(Mat image) {}
    int ImSplit(Mat image, Mat& out, int channels) {
        return 0;
    }
    Mat ImMerge(Mat image0, Mat image1) {
        Mat img;
        return img;
    }
    Mat ImResize(Mat image, Rect size, int algrithm) {
        Mat img;
        return img;
    }
    Mat ImShrink(Mat image, int BorderSize)
    {
        Mat img;
        return img;
    }
    Mat ImExpand(Mat image, int BorderSize)
    {
        Mat img;
        return img;
    }
};