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
        std::string subfix = getFileExtension(path);
        if (subfix.compare("jpg") == 0 || subfix.compare("jpeg") == 0)
        {
            unsigned char* data=NULL;
            JPEG_INFO_HEADER header={0};
            JpegRead(path.c_str(),data,&header);
            Mat image(header.width,header.height,header.channels,CV_8U,data);
            return image;
        }
        else if (subfix.compare("ppm") == 0 || subfix.compare("pgm") == 0 || subfix.compare("pbm") == 0)
        {
            unsigned char* data=NULL;
            PPM_INFO_HEADER header={};
            PPMRead(path.c_str(),data,&header);
            Mat image(header.width,header.height,header.channels,CV_8U,data);
            return image;
        }
        else if (subfix.compare("bmp") == 0)
        {
            unsigned char* data=NULL;
            PPM_INFO_HEADER header={};
            PPMRead(path.c_str(),data,&header);
            Mat image(header.width,header.height,header.channels,CV_8U,data);
            return image;
        }
        else if (subfix.compare("tiff") == 0)
        {
            unsigned char* data=NULL;
            TIFF_INFO_HEADER header={};
            TiffRead(path.c_str(),data,&header);
            Mat image(header.width,header.height,header.channels,CV_8U,data);
            return image;
        }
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