
#ifndef IMAGE_DEF_H
#define IMAGE_DEF_H

#include <Eigen/Dense>
#include <memory>
#include <cstring>
#include <cassert>
#include <stdexcept>
#include <iostream>
#include <algorithm>
#include <cstdint>
#include "imageformat.h"
#pragma once
namespace NsImage
{
    using namespace NsFormat;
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
        CV_16S,   // int16_t
        CV_32S,   // int32_t
        CV_32F,   // float
        CV_64F    // double
    };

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
        case CV_16S: return sizeof(int16_t);
        case CV_32S: return sizeof(int32_t);
        case CV_32F: return sizeof(float);
        case CV_64F: return sizeof(double);
        default:     return 0;
        }
    }
    inline size_t formatChannels(int format) {
        return int(NsFormat::getImageBitsPerPix(format) * 1.0 / 8 + 0.5);
    }
    inline size_t formatDepth(int format) {
        int imgdepth=NsFormat::getImageDepth(format);
        switch (imgdepth)
        {
        case 4:
        case 8:
            return CV_8U;
            break;
        case 12:
        case 16:
            return CV_16S;
            break;
        case 24:
        case 32:
            return CV_32S;
            break;
        case 64:
            return CV_64F;
            break;
        default:
          break;
        }
        return CV_8U;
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
            virtual size_t elemSize() const = 0;          // Bytes per pixel = channels * depthSize
        };

        // Templated implementation holding an Eigen matrix (row-major)
        template<typename T>
        struct DataImpl : public DataBase {
            Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> data;
            int rows_, cols_, channels_;

            // Constructor: allocate new memory
            DataImpl(int cols, int rows, int channels)
                : rows_(rows), cols_(cols), channels_(channels),
                data(rows, cols* channels) {
                data.setZero();  // Initialize to zero
            }

            // Constructor: wrap external data (no copy, no ownership)
            DataImpl(int cols, int rows, int channels, T* external_data)
                : rows_(rows), cols_(cols), channels_(channels),
                data(Eigen::Map<Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(
                    external_data, rows, cols* channels)) {
            }
            // Constructor: deep copy from an Eigen matrix (any storage order)
            template<typename Derived>
            DataImpl(int cols, int rows, int channels, const Eigen::MatrixBase<Derived>& eigen_mat)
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
                if (std::is_same<T, int16_t>::value) return CV_16S;
                if (std::is_same<T, int32_t>::value) return CV_32S;
                if (std::is_same<T, float>::value)   return CV_32F;
                if (std::is_same<T, double>::value)  return CV_64F;
                return -1;
            }

            int rows() const override { return rows_; }
            int cols() const override { return cols_; }
            int channels() const override { return channels_; }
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
        int depth_;                        //  format of data
        int step_;                            // Bytes per row = cols_ * channels_ * depthSize(depth)

        // YUV/YUVA self-owned allocation rule:
        //   capacity = max(YUVA baseline 4 B/px, actual format size)
        // The YUVA bound covers YUV444 (3 B/px) and leaves extra slack for
        // subsampled layouts; formats larger than the baseline (Y416 = 8 B/px,
        // padded tiled variants) auto-expand.  Returns the channel count for
        // a CV_8U DataImpl that realizes this capacity.
        static int yuvAllocChannels(int cols, int rows, int format) {
            uint64_t pix = static_cast<uint64_t>(cols) * static_cast<uint64_t>(rows);
            if (pix == 0) return 0;
            uint64_t actual = NsFormat::caculateImageSize(
                static_cast<unsigned>(cols), static_cast<unsigned>(rows), format);
            uint64_t cap = std::max<uint64_t>(actual, pix * 4);
            return static_cast<int>((cap + pix - 1) / pix);
        }

    public:
        // ----- Constructors -----
        // Default: empty matrix
        Mat() : data_ptr(nullptr), offset_row(0), offset_col(0),
            rows_(0), cols_(0), channels_(0), step_(0),depth_(0),format_(IMAGE_FORMAT_NONE) {
        }

        // Create a new matrix with allocated memory
        Mat(int cols, int rows, int channels, int depth = CV_8U)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols),
            depth_(depth), channels_(channels),format_(IMAGE_FORMAT_NONE) {
            if (depth == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols, channels);
           else if (depth == CV_16S)
                data_ptr = std::make_shared<DataImpl<int16_t>>(rows, cols, channels);
            else if (depth == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols, channels);
            else if (depth == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols, channels);
            else if (depth == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols, channels);
            else
                throw std::runtime_error("Unsupported depth");
            step_ = static_cast<int>(cols * channels * depthSize(depth));
        }

        // Constructor using external data pointer (no copy, no ownership)
        Mat(int cols, int rows,int format, void* external_data)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols),depth_(static_cast<int>(formatDepth(format))),
             channels_(static_cast<int>(formatChannels(format))),format_(format) {
            if (!external_data)
                throw std::runtime_error("Null external data pointer");
            if (depth_ == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows_, cols_, channels_, static_cast<uint8_t*>(external_data));
            else if (depth_ == CV_16S)
                data_ptr = std::make_shared<DataImpl<int16_t>>(rows_, cols_, channels_, static_cast<int16_t*>(external_data));
            else if (depth_ == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows_, cols_, channels_, static_cast<int32_t*>(external_data));
            else if (depth_ == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows_, cols_, channels_, static_cast<float*>(external_data));
            else if (depth_ == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(rows_, cols_, channels_, static_cast<double*>(external_data));
            else
                throw std::runtime_error("Unsupported depth");
            step_ = static_cast<int>(cols * channels_ * depthSize(depth_));
        }
        // Construct an owning Mat from a format tag.
        //
        // - Normal (interleaved) formats: exact allocation derived from
        //   formatChannels()/formatDepth().
        // - YUV/YUVA planar & packed formats: allocated with the family upper
        //   bound (YUVA 4 B/px, which covers YUV444's 3 B/px), auto-expanded
        //   to fit formats larger than the baseline (Y416 = 8 B/px, padded
        //   tiled variants).  Subsampled layouts therefore intentionally
        //   carry extra free memory.
        //
        // YUV semantics: the buffer is a flat blob of caculateImageSize()
        // bytes.  Interleaved pixel addressing (at<T>/ptr<T>) is not
        // meaningful for planar layouts — it stays in bounds but does not
        // address planes.  Access YUV pixels through
        // NsPixel::getPixValueByFormat / setPixValueByFormat on data().
        // channels()/step() report the format-derived values, not the
        // allocation capacity.
        Mat(int cols, int rows, ImgFormat format)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols),
            channels_(static_cast<int>(formatChannels(format))),
            format_(static_cast<int>(format)),
            depth_(static_cast<int>(formatDepth(format))) {
            if (NsFormat::isYUVFormat(format_)) {
                int allocCh = yuvAllocChannels(cols_, rows_, format_);
                data_ptr = std::make_shared<DataImpl<uint8_t>>(cols_, rows_, allocCh);
            }
            else if (depth_ == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(cols_, rows_, channels_);
            else if (depth_ == CV_16S)
                data_ptr = std::make_shared<DataImpl<int16_t>>(cols_, rows_, channels_);
            else if (depth_ == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(cols_, rows_, channels_);
            else if (depth_ == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(cols_, rows_, channels_);
            else if (depth_ == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(cols_, rows_, channels_);
            else
                throw std::runtime_error("Unsupported depth");
            step_ = static_cast<int>(cols * channels_ * depthSize(depth_));
        }
        // Constructor taking an Eigen matrix (deep copy)
        // The eigen matrix is assumed to have dimensions (rows, cols * channels) with interleaved channels.
        // If the user provides a single-channel matrix, channels must be 1.
        template<typename Derived>
        Mat(int cols, int rows, int channels, const Eigen::MatrixBase<Derived>& eigen_mat)
            : offset_row(0), offset_col(0), rows_(rows), cols_(cols), channels_(channels),format_(IMAGE_FORMAT_NONE) {
            static_assert(std::is_same<typename Derived::Scalar, double>::value ||
                std::is_same<typename Derived::Scalar, float>::value ||
                std::is_same<typename Derived::Scalar, int16_t>::value ||
                std::is_same<typename Derived::Scalar, int32_t>::value ||
                std::is_same<typename Derived::Scalar, uint8_t>::value,
                "Unsupported scalar type in Eigen matrix");
            // Determine depth from scalar type
            if (std::is_same<typename Derived::Scalar, uint8_t>::value) depth_ = CV_8U;
            else if (std::is_same<typename Derived::Scalar, int16_t>::value) depth_ = CV_16S;
            else if (std::is_same<typename Derived::Scalar, int32_t>::value) depth_ = CV_32S;
            else if (std::is_same<typename Derived::Scalar, float>::value) depth_ = CV_32F;
            else depth_ = CV_64F;  // double

            if (depth_ == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols, channels, eigen_mat);
            else if (depth_ == CV_16S)
                data_ptr = std::make_shared<DataImpl<int16_t>>(rows, cols, channels, eigen_mat);
            else if (depth_ == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols, channels, eigen_mat);
            else if (depth_ == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols, channels, eigen_mat);
            else
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols, channels, eigen_mat);

            step_ = static_cast<int>(cols * channels * depthSize(depth_));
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
            depth_(parent.depth_),
            format_(parent.format_),
            step_(parent.step_) {
            assert(row_start >= 0 && row_end <= parent.rows_ &&
                col_start >= 0 && col_end <= parent.cols_);
        }

        // Assignment (shallow copy)
        Mat& operator=(const Mat& other) = default;

        // ----- Deep copy -----
        Mat clone() const {
            if (empty()) return Mat();
            if (NsFormat::isYUVFormat(format_)) {
                // YUV/YUVA planar & packed buffers are flat blobs of
                // caculateImageSize() bytes: copy them wholesale instead of
                // row-wise.  Requires a continuous source (a planar sub-rect
                // of an ROI view has no meaningful byte layout).
                // Error policy (image.h must stay free of custom includes):
                // trap in debug via assert, degrade to an empty Mat in
                // release — callers must check empty() after clone().
                if (offset_row != 0 || offset_col != 0) {
                    assert(false && "Mat::clone: YUV clone requires a continuous source");
                    return Mat();
                }
                unsigned actual = NsFormat::caculateImageSize(
                    static_cast<unsigned>(cols_), static_cast<unsigned>(rows_), format_);
                if (actual == 0) {
                    assert(false && "Mat::clone: unsupported YUV format");
                    return Mat();
                }
                Mat result;
                result.rows_ = rows_;
                result.cols_ = cols_;
                result.channels_ = static_cast<int>(formatChannels(format_));
                result.format_ = format_;
                result.depth_ = static_cast<int>(formatDepth(format_));
                int allocCh = yuvAllocChannels(cols_, rows_, format_);
                result.data_ptr = std::make_shared<DataImpl<uint8_t>>(cols_, rows_, allocCh);
                result.step_ = static_cast<int>(cols_ * result.channels_ * depthSize(result.depth_));
                std::memcpy(result.data_ptr->ptr(), data_ptr->ptr(), actual);
                return result;
            }
            Mat result(cols_, rows_, channels_, depth_);
            result.format_ = format_;
            size_t row_bytes = cols_ * channels_ * depthSize(depth_);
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
                (std::is_same<T, int16_t>::value && depth() == CV_16S) ||
                (std::is_same<T, int32_t>::value && depth() == CV_32S) ||
                (std::is_same<T, float>::value && depth() == CV_32F) ||
                (std::is_same<T, double>::value && depth() == CV_64F));
            size_t elem_sz = depthSize(depth_);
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
        int depth() const { return depth_;}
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
            assert((std::is_same<T, uint8_t>::value && depth_ == CV_8U) ||
                   (std::is_same<T, int16_t>::value && depth_ == CV_16S) ||
                   (std::is_same<T, int32_t>::value && depth_ == CV_32S) ||
                   (std::is_same<T, float>::value && depth_ == CV_32F) ||
                   (std::is_same<T, double>::value && depth_ == CV_64F));
            assert(isContinuous());
            return static_cast<DataImpl<T> *>(data_ptr.get())->data;
        }
    };

    // ========================================================================
    // Image I/O — high-level read / write / probe
    // ========================================================================

    /**
     * @brief Read an image file (auto-detect format). Returns an owning Mat.
     * @param path  File path to a supported image (PNG, JPEG, BMP, GIF, TIFF,
     *              PPM, PGM, PBM, XBM, XPM, etc.).
     * @return Mat with the decoded image data, or empty Mat on failure.
     */
    Mat ImRead(std::string path);

    /**
     * @brief Read raw pixel data from a file with known dimensions and format.
     * @param path    File path.
     * @param width   Expected image width.
     * @param height  Expected image height.
     * @param format  ImgFormat of the raw data in the file.
     * @return Mat wrapping the raw data, or empty Mat on failure.
     */
    Mat ImRead(std::string path, int width, int height, int format);

    /**
     * @brief Read all frames from a multi-frame image (GIF, multi-page TIFF).
     *        For single-frame images, returns a vector with one Mat element.
     * @param path  File path.
     * @return Vector of Mat objects, one per frame. Empty vector on failure.
     */
    std::vector<Mat> ImReadAll(std::string path);

    /**
     * @brief Write a Mat to a file (auto-detect output format).
     * @param path    Output file path.
     * @param image   Mat to write.
     * @param format  Target format (IMAGE_FORMAT_NONE for auto-detect).
     * @return 0 on success, non-zero on failure.
     */
    int ImWrite(std::string path, Mat image, int format);

    // ========================================================================
    // Image manipulation (return new Mat, no in-place modification)
    // ========================================================================

    /** @brief Deep-copy an image (equivalent to Mat::clone()). */
    Mat ImCopy(Mat image);

    /**
     * @brief Extract an ROI (region of interest) as a view (no data copy).
     * @param image  Source image.
     * @param rect   Region to extract (x, y, w, h).
     * @return ROI view sharing the parent's data buffer.
     */
    Mat ImClip(Mat image, Rect rect);

    /**
     * @brief Vertical flip: mirror the image top-to-bottom.
     * @return New Mat with flipped data (deep copy).
     */
    Mat ImFlip(Mat image);

    /**
     * @brief Split a single channel from a multi-channel image.
     * @param image    Source multi-channel image.
     * @param out      [out] Destination single-channel buffer (pre-allocated).
     * @param channels  Zero-based channel index to extract.
     * @return 0 on success.
     */
    int ImSplit(Mat image, Mat& out, int channels);

    /**
     * @brief Merge two images by averaging each pixel.
     * @param image0  First source image.
     * @param image1  Second source image (must match dimensions).
     * @return New Mat with averaged pixels.
     */
    Mat ImMerge(Mat image0, Mat image1);

    /** @brief Convolve an image with a kernel (TODO: not yet implemented). */
    Mat ImConvol(Mat image, Mat kernel);

    /** @brief Shrink / erode borders (TODO: not yet implemented). */
    Mat ImShrink(Mat image, int BorderSize);

    /** @brief Expand / dilate borders (TODO: not yet implemented). */
    Mat ImExpand(Mat image, int BorderSize);

    // ========================================================================
    // Color-space conversion
    // ========================================================================

    /**
     * @brief Convert between color spaces (XYZ <-> sRGB).
     *
     * XYZ images require CV_32F or CV_64F depth.
     * sRGB images require CV_8U depth.
     *
     * @param src    Source Mat.
     * @param dst    Destination Mat (pre-allocated with correct depth/size).
     * @param flags  CV_TRANS_RGB_TO_XYZ or CV_TRANS_XYZ_TO_RGB.
     * @return 0 on success, non-zero on failure.
     */
    int ImConvert(Mat src, Mat dst, MatCsTransFlags flags);

    // ========================================================================
    // Low-level I/O — raw buffers (for YUV, RAW, and other non-RGB formats)
    // ========================================================================

    /**
     * @brief Read raw pixel data from a file with known dimensions and format.
     * @param path    File path.
     * @param width   Image width in pixels.
     * @param height  Image height in pixels.
     * @param format  ImgFormat of the raw data.
     * @param image   [in/out] If non-NULL, reads into the provided buffer.
     *                If NULL, allocates a new buffer (malloc).
     * @return IMAGE_ERROR_OK (0) on success, negative error code on failure.
     */
    int ImRead(std::string path, int width, int height, int format,
               unsigned char*& image);

    /**
     * @brief Write raw pixel data to a file.
     * @param path    Output file path.
     * @param width   Image width.
     * @param height  Image height.
     * @param format  ImgFormat of the pixel data.
     * @param image   Raw pixel buffer to write.
     * @return IMAGE_ERROR_OK (0) on success, negative error code on failure.
     */
    int ImWrite(std::string path, int width, int height, int format,
                unsigned char* image);

    /**
     * @brief Probe an image file: get dimensions, channels, and format
     *        without fully decoding the pixel data.
     * @param path      File path.
     * @param width     [out] Image width.
     * @param height    [out] Image height.
     * @param channels  [out] Number of channels.
     * @param format    [out] ImgFormat of the file.
     * @param size      [out] File size in bytes.
     * @return 0 on success, -1 on unrecognized format.
     */
    int ImProbe(std::string path, int& width, int& height, int& channels,
                int& format, unsigned long& size);

    /**
     * @brief Convert between raw pixel formats (YUV<->RGB, RAW<->RGB, etc.).
     * @param width      Image width.
     * @param height     Image height.
     * @param srcFormat  Source ImgFormat.
     * @param src        Source pixel buffer.
     * @param dstFormat  Destination ImgFormat.
     * @param dst        Destination pixel buffer (pre-allocated).
     * @return IMAGE_ERROR_OK (0) on success, negative error code on failure.
     */
    int ImConvert(int width, int height, int srcFormat, unsigned char* src,
                  int dstFormat, unsigned char* dst);

    /**
     * @brief Scale (resize) an image between two raw buffers.
     * @param srcW    Source width.
     * @param srcH    Source height.
     * @param src     Source pixel buffer.
     * @param dstW    Destination width.
     * @param dstH    Destination height.
     * @param format  ImgFormat of both buffers.
     * @param dst     Destination pixel buffer (pre-allocated).
     * @return 0 on success, non-zero on failure.
     */
    int ImScale(int srcW, int srcH, unsigned char* src,
                int dstW, int dstH, int format, unsigned char* dst);

    int ImRotate(int srcW, int srcH, unsigned char* src,
                 int dstW, int dstH, int format, int angle,
                 unsigned char* dst);

    int ImDenoise(int width, int height, int format,
                  unsigned char* src, unsigned char* dst,
                  int algorithm);
};
#endif