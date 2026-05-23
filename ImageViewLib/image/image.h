
#ifndef IMAGE_DEF_H
#define IMAGE_DEF_H

#include <Eigen/Dense>
#include <memory>
#include <cstring>
#include <cassert>
#include <stdexcept>
#include <iostream>
#pragma once
namespace NsImage
{
    typedef struct _Rect
    {
        int x;
        int y;
        int w;
        int h;
    }Rect;

    // Depth types
    enum MatDepth {
        CV_8U = 0,   // uint8_t
        CV_32S = 1,   // int32_t
        CV_32F = 2,   // float
        CV_64F = 3    // double
    };
    // Depth types
    typedef enum _MatFormat {
        CV_FMT_RGBA = 0,
        CV_FMT_RGB24,
        CV_FMT_YUV,
        CV_FMT_AYUV,
        CV_FMT_YUYV,
        CV_FMT_GRAY,
        CV_FMT_BAYER_RGGB,
        CV_FMT_BAYER_BGGR,
        CV_FMT_BAYER_GRBG,
        CV_FMT_BAYER_GBRG,
    }MatFormat;

    // Depth types
    typedef enum _MatCsTransFlags {
        CV_TRANS_UNKOWN = 0,
        CV_TRANS_RGB_TO_XYZ ,
        CV_TRANS_XYZ_TO_RGB
    }MatCsTransFlags;
    // Helper: get size of one channel element
    inline size_t depthSize(int depth) {
        switch (depth) {
        case CV_8U:  return sizeof(uint8_t);
        case CV_32S: return sizeof(int32_t);
        case CV_32F: return sizeof(float);
        case CV_64F: return sizeof(double);
        default:     return 0;
        }
    }
    inline size_t formatChannels(int format) {
        int channels=0;
        switch (format) {
        case CV_FMT_RGBA:
        case CV_FMT_AYUV:
          channels= 4;
          break;
        case CV_FMT_RGB24:
        case CV_FMT_YUV:
          channels= 3;
          break;
       case CV_FMT_YUYV:
          channels= 2;
          break;
       case CV_FMT_GRAY:
       case CV_FMT_BAYER_RGGB:
       case CV_FMT_BAYER_BGGR:
       case CV_FMT_BAYER_GRBG:
       case CV_FMT_BAYER_GBRG:
          channels= 1;
          break;
        default:    
         return 0;
        }
        return channels;
    }

    inline size_t formatDepth(int format) {
        int depth=0;
        switch (format) {
        case CV_FMT_RGBA:
        case CV_FMT_AYUV:
        case CV_FMT_RGB24:
        case CV_FMT_YUV:
       case CV_FMT_YUYV:
       case CV_FMT_GRAY:
       case CV_FMT_BAYER_RGGB:
       case CV_FMT_BAYER_BGGR:
       case CV_FMT_BAYER_GRBG:
       case CV_FMT_BAYER_GBRG:
          depth= CV_8U;
          break;
        default:    
         return 0;
        }
        return depth;
    }
    class Mat {
    private:
        // ----- Type-erased base class for data storage -----
        struct DataBase {
            virtual ~DataBase() = default;
            virtual DataBase* clone() const = 0;          // Deep copy of the whole data block
            virtual void* ptr() = 0;                      // Raw data pointer
            virtual const void* ptr() const = 0;
            virtual int depth() const = 0;
            virtual int rows() const = 0;                 // Number of rows (original)
            virtual int cols() const = 0;                 // Number of cols (original, without channels)
            virtual int channels() const = 0;
            virtual int format() const = 0;
            virtual size_t elemSize() const = 0;          // Bytes per pixel = channels * depthSize
        };

        // Templated implementation holding an Eigen matrix (row-major)
        template<typename T>
        struct DataImpl : public DataBase {
            Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> data;
            int rows_, cols_, channels_, format_;

            // Constructor: allocate new memory
            DataImpl(int rows, int cols, int channels)
                : rows_(rows), cols_(cols), channels_(channels),format_(CV_FMT_RGBA),
                data(rows, cols* channels) {
                data.setZero();  // Initialize to zero
            }

            // Constructor: wrap external data (no copy, no ownership)
            DataImpl(int rows, int cols, int channels, T* external_data)
                : rows_(rows), cols_(cols), channels_(channels),format_(CV_FMT_RGBA),
                data(Eigen::Map<Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(
                    external_data, rows, cols* channels)) {
            }
            // Constructor: wrap external data (no copy, no ownership)
            DataImpl(int rows, int cols, MatFormat format, T* external_data)
                : rows_(rows), cols_(cols), format_(format)
            {
                channels_ = formatChannels(format);
                data = Eigen::Map<Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(
                    external_data, rows, cols * channels_);
            }
            // Constructor: deep copy from an Eigen matrix (any storage order)
            template<typename Derived>
            DataImpl(int rows, int cols, int channels, const Eigen::MatrixBase<Derived>& eigen_mat)
                : rows_(rows), cols_(cols), channels_(channels),
                data(rows, cols* channels) {
                // If the input matrix is already row-major and has the right dimensions,
                // we can copy directly; otherwise we need to reorder.
                // Since Eigen matrices are column-major by default, we must copy element by element
                // to ensure row-major layout.
                for (int i = 0; i < rows; ++i) {
                    for (int j = 0; j < cols; ++j) {
                        for (int c = 0; c < channels; ++c) {
                            // The input matrix is assumed to have columns = cols * channels
                            // or be a single-channel matrix with columns = cols
                            // For simplicity, we assume the input matrix is already in the form
                            // (rows, cols * channels) with pixel-interleaved channels.
                            // If the user provides a single-channel matrix, channels must be 1.
                            data(i, j * channels + c) = eigen_mat(i, j * channels + c);
                        }
                    }
                }
            }

            // Clone: deep copy of the entire data block
            DataBase* clone() const override {
                auto* new_impl = new DataImpl<T>(rows_, cols_, channels_);
                new_impl->data = data;  // Eigen handles deep copy
                return new_impl;
            }

            void* ptr() override { return data.data(); }
            const void* ptr() const override { return data.data(); }

            int depth() const override {
                if (std::is_same<T, uint8_t>::value) return CV_8U;
                if (std::is_same<T, int32_t>::value) return CV_32S;
                if (std::is_same<T, float>::value)   return CV_32F;
                if (std::is_same<T, double>::value)  return CV_64F;
                return -1;
            }

            int rows() const override { return rows_; }
            int cols() const override { return cols_; }
            int channels() const override { return channels_; }
            int format() const override { return format_; }
            size_t elemSize() const override { return sizeof(T) * channels_; }
        };

        // ----- Member variables -----
        std::shared_ptr<DataBase> data_ptr;   // Shared data (reference counted)
        int offset_row;                       // ROI start row (relative to underlying matrix)
        int offset_col;                       // ROI start col (relative to underlying matrix)
        int rows_;                            // Current number of rows
        int cols_;                            // Current number of cols (original, without channels)
        int channels_;                        // Number of channels
        int format_;                        //  format of data
        int step_;                            // Bytes per row = cols_ * channels_ * depthSize(depth)

    public:
        // ----- Constructors -----
        // Default: empty matrix
        Mat() : data_ptr(nullptr), offset_row(0), offset_col(0),
            rows_(0), cols_(0), channels_(0), step_(0),format_(CV_FMT_RGBA) {
        }

        // Create a new matrix with allocated memory
        Mat(int rows, int cols, int channels, int depth = CV_8U)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols), channels_(channels),format_(CV_FMT_RGBA) {
            if (depth == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols, channels);
            else if (depth == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols, channels);
            else if (depth == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols, channels);
            else if (depth == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols, channels);
            else
                throw std::runtime_error("Unsupported depth");
            step_ = cols * channels * depthSize(depth);
        }

        // Constructor using external data pointer (no copy, no ownership)
        Mat(int rows, int cols, int channels, int depth, void* external_data)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols), channels_(channels),format_(CV_FMT_RGBA) {
            if (!external_data)
                throw std::runtime_error("Null external data pointer");
            if (depth == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols, channels, static_cast<uint8_t*>(external_data));
            else if (depth == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols, channels, static_cast<int32_t*>(external_data));
            else if (depth == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols, channels, static_cast<float*>(external_data));
            else if (depth == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols, channels, static_cast<double*>(external_data));
            else
                throw std::runtime_error("Unsupported depth");
            step_ = cols * channels * depthSize(depth);
        }

        // Constructor using external data pointer (no copy, no ownership)
        Mat(int rows, int cols, MatFormat format, void* external_data)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols), format_(format) {
            if (!external_data)
                throw std::runtime_error("Null external data pointer");
            channels_ = formatChannels(format);
            int depth = formatDepth(format);
            if (depth == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols, format, static_cast<uint8_t*>(external_data));
            else if (depth == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols, format, static_cast<int32_t*>(external_data));
            else if (depth == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols, format, static_cast<float*>(external_data));
            else if (depth == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols, format, static_cast<double*>(external_data));
            else
                throw std::runtime_error("Unsupported depth");
            step_ = cols * channels_ * depthSize(depth);
        }
        // Constructor taking an Eigen matrix (deep copy)
        // The eigen matrix is assumed to have dimensions (rows, cols * channels) with interleaved channels.
        // If the user provides a single-channel matrix, channels must be 1.
        template<typename Derived>
        Mat(int rows, int cols, int channels, const Eigen::MatrixBase<Derived>& eigen_mat)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols), channels_(channels) {
            static_assert(std::is_same<typename Derived::Scalar, double>::value ||
                std::is_same<typename Derived::Scalar, float>::value ||
                std::is_same<typename Derived::Scalar, int32_t>::value ||
                std::is_same<typename Derived::Scalar, uint8_t>::value,
                "Unsupported scalar type in Eigen matrix");
            // Determine depth from scalar type
            int depth;
            if (std::is_same<typename Derived::Scalar, uint8_t>::value) depth = CV_8U;
            else if (std::is_same<typename Derived::Scalar, int32_t>::value) depth = CV_32S;
            else if (std::is_same<typename Derived::Scalar, float>::value) depth = CV_32F;
            else depth = CV_64F;  // double

            if (depth == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols, channels, eigen_mat);
            else if (depth == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols, channels, eigen_mat);
            else if (depth == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols, channels, eigen_mat);
            else
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols, channels, eigen_mat);

            step_ = cols * channels * depthSize(depth);
        }

        // Shallow copy constructor (shares data)
        Mat(const Mat& other) = default;

        // ROI constructor (submatrix, shares data with parent)
        Mat(const Mat& parent, int row_start, int row_end, int col_start, int col_end)
            : data_ptr(parent.data_ptr),
            offset_row(parent.offset_row + row_start),
            offset_col(parent.offset_col + col_start),
            rows_(row_end - row_start),
            cols_(col_end - col_start),
            channels_(parent.channels_),
            step_(parent.step_) {
            assert(row_start >= 0 && row_end <= parent.rows_ &&
                col_start >= 0 && col_end <= parent.cols_);
        }

        // Assignment (shallow copy)
        Mat& operator=(const Mat& other) = default;

        // ----- Deep copy -----
        Mat clone() const {
            if (empty()) return Mat();
            Mat result(rows_, cols_, channels_, depth());
            size_t row_bytes = cols_ * channels_ * depthSize(depth());
            const uint8_t* src_base = static_cast<const uint8_t*>(data_ptr->ptr());
            uint8_t* dst_base = static_cast<uint8_t*>(result.data_ptr->ptr());
            for (int i = 0; i < rows_; ++i) {
                const uint8_t* src_row = src_base + (offset_row + i) * step_ + offset_col * channels_ * depthSize(depth());
                uint8_t* dst_row = dst_base + i * result.step_;
                std::memcpy(dst_row, src_row, row_bytes);
            }
            return result;
        }

        void copyTo(Mat& dst) const {
            dst = clone();
        }

        // ----- Element access with channel support -----
        template<typename T>
        T& at(int row, int col, int channel = 0) {
            assert(!empty());
            assert(row >= 0 && row < rows_);
            assert(col >= 0 && col < cols_);
            assert(channel >= 0 && channel < channels_);
            // Optional: check type consistency
            assert((std::is_same<T, uint8_t>::value && depth() == CV_8U) ||
                (std::is_same<T, int32_t>::value && depth() == CV_32S) ||
                (std::is_same<T, float>::value && depth() == CV_32F) ||
                (std::is_same<T, double>::value && depth() == CV_64F));
            size_t elem_sz = depthSize(depth());
            uint8_t* base = static_cast<uint8_t*>(data_ptr->ptr());
            size_t offset = (offset_row + row) * step_ +
                (offset_col + col) * channels_ * elem_sz +
                channel * elem_sz;
            return *reinterpret_cast<T*>(base + offset);
        }

        template<typename T>
        const T& at(int row, int col, int channel = 0) const {
            return const_cast<Mat*>(this)->at<T>(row, col, channel);
        }

        // Row pointer (points to the first channel of the first pixel in the row)
        template<typename T>
        T* ptr(int row) {
            return &at<T>(row, 0, 0);
        }

        template<typename T>
        const T* ptr(int row) const {
            return &at<T>(row, 0, 0);
        }
        unsigned char* data() {
            return &at<unsigned char>(0, 0, 0);
        }
        // ----- Properties -----
        int rows() const { return rows_; }
        int cols() const { return cols_; }
        int channels() const { return channels_; }
        int format() const { return format_; }
        int depth() const { return data_ptr ? data_ptr->depth() : -1; }
        int step() const { return step_; }
        bool empty() const { return rows_ == 0 || cols_ == 0 || !data_ptr; }
        int total() const { return rows_ * cols_; }
        bool isContinuous() const {
            return offset_row == 0 && offset_col == 0 &&
                rows_ == (data_ptr ? data_ptr->rows() : 0) &&
                cols_ == (data_ptr ? data_ptr->cols() : 0);
        }
        size_t elemSize() const { return data_ptr ? data_ptr->elemSize() : 0; }

        // ----- Access underlying Eigen matrix (only if continuous and correct type) -----
        template <typename T>
        Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> &getEigenMatrix()
        {
            assert(!empty());
            assert((std::is_same<T, uint8_t>::value && depth() == CV_8U) ||
                   (std::is_same<T, int32_t>::value && depth() == CV_32S) ||
                   (std::is_same<T, float>::value && depth() == CV_32F) ||
                   (std::is_same<T, double>::value && depth() == CV_64F));
            assert(isContinuous());
            return static_cast<DataImpl<T> *>(data_ptr.get())->data;
        }
    };
    //for only image with some rgb format
    Mat ImRead(std::string path);
    Mat ImRead(std::string path, int width, int height, int format);
    void ImWrite(std::string path, Mat image,int format);
    Mat ImCopy(Mat image);
    Mat ImClip(Mat image, Rect rect);
    Mat ImFlip(Mat image);
    int ImSplit(Mat image, Mat& out, int channels);
    Mat ImMerge(Mat image0, Mat image1);
    Mat ImConvol(Mat image, Mat kernel);
    Mat ImShrink(Mat image, int BorderSize);
    Mat ImExpand(Mat image, int BorderSize);
    /**
     * convert XYZ TO sRGB or  sRGB TO XYZ
     * XYZ Image need using CS_32F or CS_64F
     * as depth
     * sRGB Image need using CS_U8
     * as depth
     * 
     * @param component src Image
     * @param component src Image
     * @param component MatCsTransFlags
     * @return 0 for succes, others not
     */
    int ImConvert(Mat src, Mat dst, MatCsTransFlags flags);
    //for all image with rgb or yuv format
    int ImRead(std::string path, int width, int height, int format,unsigned char*& image);
    int ImWrite(std::string path, int width, int height, int format,unsigned char* image);
    int ImProbe(std::string path, int& width, int& height, int& channels, int& format, unsigned long& size);
    int ImConvert(int width, int height, int srcFormat,unsigned char* src,int dstFormat,unsigned char* dst);
    int ImScale(int srcW, int srcH,unsigned char* src,int dstW, int dstH, int format,unsigned char* dst);
};
#endif