
#ifndef IMAGE_MATH_H
#define IMAGE_MATH_H

#include <iostream>
#include <Eigen/Dense>
#include <vector>
#include <assert.h>
#include <math.h>

template<typename T>
class Image {
public:
    Image() : rows_(0), cols_(0), channels_(0), data_() {}

    Image(int rows, int cols, int channels)
        : rows_(rows), cols_(cols), channels_(channels),
          data_(rows, cols * channels) {
        data_.setZero();
    }

    Image(int rows, int cols, int channels, const T* pixelData)
        : rows_(rows), cols_(cols), channels_(channels),
          data_(Eigen::Map<const Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic>>(
                  pixelData, rows, cols * channels)) {}

    Image(const Image& other) = default;

    Image& operator=(const Image& other) = default;

    int rows() const { return rows_; }
    int cols() const { return cols_; }
    int channels() const { return channels_; }
    int total() const { return rows_ * cols_; }
    bool empty() const { return rows_ == 0 || cols_ == 0 || channels_ == 0; }

    T& at(int row, int col, int channel = 0) {
        assert(row >= 0 && row < rows_);
        assert(col >= 0 && col < cols_);
        assert(channel >= 0 && channel < channels_);
        return data_(row, col * channels_ + channel);
    }

    const T& at(int row, int col, int channel = 0) const {
        assert(row >= 0 && row < rows_);
        assert(col >= 0 && col < cols_);
        assert(channel >= 0 && channel < channels_);
        return data_(row, col * channels_ + channel);
    }

    Eigen::Matrix<T, Eigen::Dynamic, 1> pixel(int row, int col) const {
        assert(row >= 0 && row < rows_);
        assert(col >= 0 && col < cols_);
        Eigen::Matrix<T, Eigen::Dynamic, 1> pixel(channels_);
        for (int c = 0; c < channels_; ++c)
            pixel(c) = data_(row, col * channels_ + c);
        return pixel;
    }

    void setPixel(int row, int col, const Eigen::Matrix<T, Eigen::Dynamic, 1>& pixel) {
        assert(row >= 0 && row < rows_);
        assert(col >= 0 && col < cols_);
        assert(pixel.size() == channels_);
        for (int c = 0; c < channels_; ++c)
            data_(row, col * channels_ + c) = pixel(c);
    }

    Image clone() const {
        Image result;
        result.rows_ = rows_;
        result.cols_ = cols_;
        result.channels_ = channels_;
        result.data_ = data_;
        return result;
    }
    Image<T> convertToGray() const {
        assert(channels_ >= 3);
        Image<T> gray(rows_, cols_, 1);
        for (int i = 0; i < rows_; ++i) {
            for (int j = 0; j < cols_; ++j) {
                T b = at(i, j, 0);
                T g = at(i, j, 1);
                T r = at(i, j, 2);
                T grayVal = static_cast<T>(0.299 * r + 0.587 * g + 0.114 * b);
                gray.at(i, j, 0) = grayVal;
            }
        }
        return gray;
    }

    Image operator+(const Image& other) const {
        assert(rows_ == other.rows_ && cols_ == other.cols_ && channels_ == other.channels_);
        Image result;
        result.rows_ = rows_;
        result.cols_ = cols_;
        result.channels_ = channels_;
        result.data_ = data_ + other.data_;
        return result;
    }

    Image operator-(const Image& other) const {
        assert(rows_ == other.rows_ && cols_ == other.cols_ && channels_ == other.channels_);
        Image result;
        result.rows_ = rows_;
        result.cols_ = cols_;
        result.channels_ = channels_;
        result.data_ = data_ - other.data_;
        return result;
    }

    Image operator*(T scalar) const {
        Image result;
        result.rows_ = rows_;
        result.cols_ = cols_;
        result.channels_ = channels_;
        result.data_ = data_ * scalar;
        return result;
    }

    const Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic>& matrix() const {
        return data_;
    }

    void printInfo() const {
        std::cout << "Image: " << rows_ << " x " << cols_
                  << ", channels = " << channels_
                  << ", total pixels = " << total()
                  << ", data size = " << data_.size() << std::endl;
    }

private:
    int rows_, cols_, channels_;
    Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic> data_;
};
#if 0
int main() {
    // 创建 2x2 的RGB图像（3通道），初始化为0
    Image<uint8_t> img(2, 2, 3);

    // 填充像素
    img.at(0, 0, 0) = 255;  // B
    img.at(0, 0, 1) = 0;    // G
    img.at(0, 0, 2) = 0;    // R -> 红色

    img.at(0, 1, 0) = 0;
    img.at(0, 1, 1) = 255;
    img.at(0, 1, 2) = 0;    // 绿色

    img.at(1, 0, 0) = 0;
    img.at(1, 0, 1) = 0;
    img.at(1, 0, 2) = 255;  // 蓝色

    img.at(1, 1, 0) = 255;
    img.at(1, 1, 1) = 255;
    img.at(1, 1, 2) = 255;  // 白色

    img.printInfo();

    // 获取某个像素的向量表示
    auto pixel = img.pixel(0, 0);
    std::cout << "Pixel(0,0): B=" << pixel(0) << " G=" << pixel(1) << " R=" << pixel(2) << std::endl;

    // 克隆并转换为灰度
    auto gray = img.clone().convertToGray();
    gray.printInfo();
    std::cout << "Gray pixel(0,0) = " << (int)gray.at(0,0,0) << std::endl;

    // 图像加法（需要尺寸和通道相同）
    auto img2 = img.clone();
    auto added = img + img2;
    added.printInfo();
    std::cout << "Added pixel(0,0) B = " << (int)added.at(0,0,0) << std::endl; // 应该是 255+255=510 → 溢出uint8_t
    // 注意：对于uint8_t，Eigen运算会自然截断模256，与OpenCV的饱和运算不同，但保持了Eigen原生行为。

    // 使用浮点类型避免溢出
    Image<float> fimg(2,2,3);
    fimg.at(0,0,0) = 255.0f;
    auto fadded = fimg + fimg;
    std::cout << "Float added: " << fadded.at(0,0,0) << std::endl; // 510.0

    return 0;
}
#endif

int convolution2D(unsigned char** img,int image_w,int image_h,double** kernel,int kernel_w,int kernel_h,unsigned char** out);
int convert2Dto1D(unsigned char **img, int image_w, int image_h, unsigned char *out);
int convert1Dto2D(unsigned char *img, int image_w, int image_h, unsigned char **out);
void free2DData(unsigned char **data, int h);
unsigned char **alloc2DData(int w, int h);
int shrink2DDataToImage(unsigned char** img,int src_w,int src_h,unsigned char* data,int dst_w,int dst_h);
int expandImageTo2DData(unsigned char* img,int src_w,int src_h,unsigned char** data,int dst_w,int dst_h);


#define pi (double)3.14159265359

/*复数定义*/
typedef struct _COMPLEX
{
	double re;
	double im;
}COMPLEX;
COMPLEX ComplexSub(COMPLEX c1, COMPLEX c2);
COMPLEX ComplexMul(COMPLEX c1, COMPLEX c2);
COMPLEX ComplexAdd(COMPLEX c1, COMPLEX c2);
COMPLEX ComplexDiv(COMPLEX c1, COMPLEX c2);
void FFT(COMPLEX * TD, COMPLEX * FD, int power);
void IFFT(COMPLEX *FD, COMPLEX *TD, int power);
void FFT2(COMPLEX * TD, long lWidth, long lHeight, COMPLEX  * FD);
void IFFT2(COMPLEX *TD, long lWidth, long lHeight, COMPLEX * FD);

#endif