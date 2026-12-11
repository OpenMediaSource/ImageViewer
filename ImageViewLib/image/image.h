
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
#include <limits>
#include <type_traits>
#include "imageformat.h"
#include "imagebuffer.h"
#include "imagecolorinfo.h"
#pragma once

namespace ImageHdr
{
    struct ToneMapOptions;
    struct Sdr2HdrOptions;
}

namespace ImageProcess
{
    struct WatermarkOptions;
}

namespace Image
{
    using namespace Format;
    struct Rect
    {
        int x;
        int y;
        int w;
        int h;
    };

    // Depth types
    enum MatDepth {
        CV_8U = 0,   // uint8_t
        CV_16S,   // int16_t
        CV_32S,   // int32_t
        CV_32F,   // float
        CV_64F    // double
    };

    // Depth types
    enum MatCsTransFlags {
        CV_TRANS_UNKNOWN = 0,
        CV_TRANS_RGB_TO_XYZ ,
        CV_TRANS_XYZ_TO_RGB
    };
    // Helper: get size of one channel element
    inline size_t DepthSize(int depth) {
        switch (depth) {
        case CV_8U:  return sizeof(uint8_t);
        case CV_16S: return sizeof(int16_t);
        case CV_32S: return sizeof(int32_t);
        case CV_32F: return sizeof(float);
        case CV_64F: return sizeof(double);
        default:     return 0;
        }
    }
    inline size_t FormatChannels(int format) {
        return int(Format::GetImageBitsPerPix(format) * 1.0 / 8 + 0.5);
    }
    inline size_t FormatDepth(int format) {
        int imgDepth=Format::GetImageDepth(format);
        switch (imgDepth)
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
            virtual DataBase* Clone() const = 0;          // Deep copy of the whole data block
            virtual void* Ptr() = 0;                      // Raw data pointer
            virtual const void* Ptr() const = 0;
            virtual int Depth() const = 0;
            virtual int Rows() const = 0;                 // Number of rows (original)
            virtual int Cols() const = 0;                 // Number of cols (original, without channels)
            virtual int Channels() const = 0;
            virtual size_t ElemSize() const = 0;          // Bytes per pixel = channels * DepthSize
            virtual size_t ByteSize() const = 0;          // Total bytes held by the matrix storage
            virtual bool IsEigenBacked() const = 0;       // True only for DataImpl
        };

        // Templated implementation holding an Eigen matrix (row-major)
        template<typename T>
        struct DataImpl : public DataBase {
            Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> data;
            int rows_, cols_, channels_;

            // Constructor: allocate new memory (zero-initialised)
            DataImpl(int cols, int rows, int channels)
                : rows_(rows), cols_(cols), channels_(channels),
                data(rows, cols* channels) {
                data.setZero();  // Initialize to zero
            }

            // Constructor: allocate without initialising. Delegates to the
            // zero-initialised constructor when `init` is true.
            DataImpl(int cols, int rows, int channels, bool init)
                : rows_(rows), cols_(cols), channels_(channels),
                data(rows, cols* channels) {
                if (init)
                    data.setZero();
            }

            // Constructor: deep copy from an Eigen matrix (any storage order)
            template<typename Derived>
            DataImpl(int cols, int rows, int channels, const Eigen::MatrixBase<Derived>& eigenMat)
                : rows_(rows), cols_(cols), channels_(channels),
                data(rows, cols* channels) {
                // Eigen's assignment performs a vectorised copy and handles
                // row-/column-major conversion in one pass.  The per-element
                // loop this replaced was the dominant cost of Mat(eigenMat).
                // Convert explicitly when the source scalar differs (Eigen
                // rejects implicit mixed-type assignment).
                if constexpr (std::is_same<typename Derived::Scalar, T>::value)
                    data = eigenMat;
                else
                    data = eigenMat.template cast<T>();
            }

            // Clone: deep copy of the entire data block. The destination is
            // not zeroed first because the assignment overwrites every element.
            DataBase* Clone() const override {
                auto* newImpl = new DataImpl<T>(cols_, rows_, channels_, false);
                newImpl->data = data;  // Eigen handles deep copy
                return newImpl;
            }

            void* Ptr() override { return data.data(); }
            const void* Ptr() const override { return data.data(); }

            int Depth() const override {
                if (std::is_same<T, uint8_t>::value) return CV_8U;
                if (std::is_same<T, int16_t>::value) return CV_16S;
                if (std::is_same<T, int32_t>::value) return CV_32S;
                if (std::is_same<T, float>::value)   return CV_32F;
                if (std::is_same<T, double>::value)  return CV_64F;
                return -1;
            }

            int Rows() const override { return rows_; }
            int Cols() const override { return cols_; }
            int Channels() const override { return channels_; }
            size_t ElemSize() const override { return sizeof(T) * channels_; }
            size_t ByteSize() const override
            {
                return static_cast<size_t>(data.size()) * sizeof(T);
            }
            bool IsEigenBacked() const override { return true; }
        };

        // Non-Eigen storage backed by an externally owned pixel buffer.
        // Used by Mat::Adopt so decoded image data can be attached without a
        // memcpy.  Clone() performs a real deep copy for callers that need it.
        template<typename T>
        struct DataExternal : public DataBase {
            T* ptr_;
            std::shared_ptr<void> owner_;
            size_t bytes_;
            size_t stride_;
            int rows_, cols_, channels_;

            DataExternal(T* ptr, size_t bytes, size_t stride,
                         int cols, int rows, int channels,
                         std::shared_ptr<void> owner)
                : ptr_(ptr), owner_(std::move(owner)), bytes_(bytes),
                  stride_(stride), rows_(rows), cols_(cols), channels_(channels) {
            }

            DataBase* Clone() const override {
                auto* newImpl = new DataImpl<T>(cols_, rows_, channels_, false);
                const size_t rowBytes =
                    static_cast<size_t>(cols_) * channels_ * sizeof(T);
                uint8_t* dst = static_cast<uint8_t*>(newImpl->Ptr());
                const uint8_t* src = reinterpret_cast<const uint8_t*>(ptr_);
                if (stride_ == rowBytes) {
                    std::memcpy(dst, src, rowBytes * static_cast<size_t>(rows_));
                } else {
                    for (int y = 0; y < rows_; ++y)
                        std::memcpy(dst + static_cast<size_t>(y) * rowBytes,
                                    src + static_cast<size_t>(y) * stride_,
                                    rowBytes);
                }
                return newImpl;
            }

            void* Ptr() override { return ptr_; }
            const void* Ptr() const override { return ptr_; }

            int Depth() const override {
                if (std::is_same<T, uint8_t>::value) return CV_8U;
                if (std::is_same<T, int16_t>::value) return CV_16S;
                if (std::is_same<T, int32_t>::value) return CV_32S;
                if (std::is_same<T, float>::value)   return CV_32F;
                if (std::is_same<T, double>::value)  return CV_64F;
                return -1;
            }

            int Rows() const override { return rows_; }
            int Cols() const override { return cols_; }
            int Channels() const override { return channels_; }
            size_t ElemSize() const override { return sizeof(T) * channels_; }
            size_t ByteSize() const override { return bytes_; }
            bool IsEigenBacked() const override { return false; }
        };

        // ----- Member variables -----
        std::shared_ptr<DataBase> dataPtr_;   // Shared data (reference counted)
        int offsetRow_;                       // ROI start row (relative to underlying matrix)
        int offsetCol_;                       // ROI start col (relative to underlying matrix)
        int rows_;                            // Current number of rows
        int cols_;                            // Current number of cols (original, without channels)
        int channels_;                        // Number of channels
        int format_;                        //  format of data
        int depth_;                        //  format of data
        int step_;                            // Bytes per row = cols_ * channels_ * DepthSize(depth)

        // YUV/YUVA self-owned allocation rule:
        //   capacity = max(YUVA baseline 4 B/px, actual format size)
        // The YUVA bound covers YUV444 (3 B/px) and leaves extra slack for
        // subsampled layouts; formats larger than the baseline (Y416 = 8 B/px,
        // padded tiled variants) auto-expand.  Returns the channel count for
        // a CV_8U DataImpl that realizes this capacity.
        static int YuvAllocChannels(int cols, int rows, int format) {
            uint64_t pix = static_cast<uint64_t>(cols) * static_cast<uint64_t>(rows);
            if (pix == 0) return 0;
            uint64_t actual = Format::CalculateImageSize(
                static_cast<unsigned>(cols), static_cast<unsigned>(rows), format);
            uint64_t cap = std::max<uint64_t>(actual, pix * 4);
            return static_cast<int>((cap + pix - 1) / pix);
        }

        // Exact byte count of a raw/YUV pixel buffer. Returns 0 for file
        // formats, IMAGE_FORMAT_NONE and unsupported dimensions.
        static size_t FormatByteSize(int cols, int rows, int format) {
            if (cols <= 0 || rows <= 0 ||
                format == IMAGE_FORMAT_NONE || Format::IsNormalFormat(format))
                return 0;
            return Format::CalculateImageSize(
                static_cast<unsigned>(cols), static_cast<unsigned>(rows), format);
        }

        static size_t MatrixByteSize(int cols, int rows, int channels, int depth) {
            if (cols <= 0 || rows <= 0 || channels <= 0)
                return 0;
            return static_cast<size_t>(cols) * static_cast<size_t>(rows) *
                static_cast<size_t>(channels) * DepthSize(depth);
        }

        // Allocate an owning typed block. `init` controls whether the block
        // is zero-filled; copy paths pass false to skip a redundant pass.
        template<typename T>
        static std::shared_ptr<DataBase> AllocTyped(int cols, int rows,
                                                    int channels, bool init) {
            return std::make_shared<DataImpl<T>>(cols, rows, channels, init);
        }

        static std::shared_ptr<DataBase> AllocOwned(int cols, int rows,
                                                    int channels, int depth,
                                                    bool init = true) {
            switch (depth) {
            case CV_8U:  return AllocTyped<uint8_t>(cols, rows, channels, init);
            case CV_16S: return AllocTyped<int16_t>(cols, rows, channels, init);
            case CV_32S: return AllocTyped<int32_t>(cols, rows, channels, init);
            case CV_32F: return AllocTyped<float>(cols, rows, channels, init);
            case CV_64F: return AllocTyped<double>(cols, rows, channels, init);
            default:     throw std::runtime_error("Unsupported depth");
            }
        }

    public:
        // ----- Constructors -----
        // Default: empty matrix
        Mat() : dataPtr_(nullptr), offsetRow_(0), offsetCol_(0),
            rows_(0), cols_(0), channels_(0), step_(0),depth_(0),format_(IMAGE_FORMAT_NONE) {
        }

        // Create a new matrix with allocated memory
        Mat(int cols, int rows, int channels, int depth = CV_8U)
            : offsetRow_(0), offsetCol_(0), rows_(rows), cols_(cols),
            depth_(depth), channels_(channels),format_(IMAGE_FORMAT_NONE) {
            dataPtr_ = AllocOwned(cols, rows, channels, depth);
            step_ = static_cast<int>(cols * channels * DepthSize(depth));
        }

        // Constructor using an external data pointer.
        //
        // The caller's buffer is always deep-copied into Mat-owned storage:
        // dense layouts map one-to-one onto the interleaved matrix, while
        // non-dense layouts (NV12/I420/Y16/BAYER/...) copy only the exact
        // format byte count.  Mapping the latter directly would make Eigen
        // address more memory than the source buffer holds.
        Mat(int cols, int rows,int format, void* external_data)
            : offsetRow_(0), offsetCol_(0), rows_(rows), cols_(cols),depth_(static_cast<int>(FormatDepth(format))),
             channels_(static_cast<int>(FormatChannels(format))),format_(format) {
            if (!external_data)
                throw std::runtime_error("Null external data pointer");

            const size_t actualBytes = FormatByteSize(cols_, rows_, format_);
            const size_t matrixBytes = MatrixByteSize(cols_, rows_, channels_, depth_);
            const bool nonDense =
                actualBytes != 0 && actualBytes != matrixBytes;

            if (nonDense)
            {
                // Flat planar/packed blob: allocate enough channels for the
                // exact format size, then copy those bytes verbatim.
                const size_t elemSize = DepthSize(depth_);
                const size_t pixels = static_cast<size_t>(cols_) * static_cast<size_t>(rows_);
                int allocChannels = channels_;
                if (elemSize != 0 && pixels != 0 && actualBytes > matrixBytes)
                {
                    const size_t neededChannels =
                        (actualBytes + pixels * elemSize - 1) / (pixels * elemSize);
                    if (neededChannels > static_cast<size_t>(allocChannels))
                        allocChannels = static_cast<int>(neededChannels);
                }

                dataPtr_ = AllocOwned(cols_, rows_, allocChannels, depth_, false);
                if (dataPtr_->ByteSize() < actualBytes)
                    throw std::runtime_error("External image buffer is too small");
                std::memcpy(dataPtr_->Ptr(), external_data, actualBytes);
            }
            else
            {
                // Dense layout: the whole matrix is overwritten, so skip the
                // zero-fill and copy in a single memcpy.
                dataPtr_ = AllocOwned(cols_, rows_, channels_, depth_, false);
                if (dataPtr_->ByteSize() < matrixBytes)
                    throw std::runtime_error("External image buffer is too small");
                if (matrixBytes != 0)
                    std::memcpy(dataPtr_->Ptr(), external_data, matrixBytes);
            }
            step_ = static_cast<int>(cols * channels_ * DepthSize(depth_));
        }
        // Construct an owning Mat from a format tag.
        //
        // - Normal (interleaved) formats: exact allocation derived from
        //   FormatChannels()/FormatDepth().
        // - YUV/YUVA planar & packed formats: allocated with the family upper
        //   bound (YUVA 4 B/px, which covers YUV444's 3 B/px), auto-expanded
        //   to fit formats larger than the baseline (Y416 = 8 B/px, padded
        //   tiled variants).  Subsampled layouts therefore intentionally
        //   carry extra free memory.
        //
        // YUV semantics: the buffer is a flat blob of CalculateImageSize()
        // bytes.  Interleaved pixel addressing (At<T>/Ptr<T>) is not
        // meaningful for planar layouts 鈥?it stays in bounds but does not
        // address planes.  Access YUV pixels through
        // Pixel::GetPixValueByFormat / SetPixValueByFormat on Data().
        // Channels()/Step() report the format-derived values, not the
        // allocation capacity.
        Mat(int cols, int rows, ImgFormat format)
            : offsetRow_(0), offsetCol_(0), rows_(rows), cols_(cols),
            channels_(static_cast<int>(FormatChannels(format))),
            format_(static_cast<int>(format)),
            depth_(static_cast<int>(FormatDepth(format))) {
            if (Format::IsYUVFormat(format_)) {
                int allocCh = YuvAllocChannels(cols_, rows_, format_);
                dataPtr_ = AllocOwned(cols_, rows_, allocCh, CV_8U);
            }
            else {
                dataPtr_ = AllocOwned(cols_, rows_, channels_, depth_);
            }
            step_ = static_cast<int>(cols * channels_ * DepthSize(depth_));
        }
        // Constructor taking an Eigen matrix (deep copy)
        // The eigen matrix is assumed to have dimensions (rows, cols * channels) with interleaved channels.
        // If the user provides a single-channel matrix, channels must be 1.
        template<typename Derived>
        Mat(int cols, int rows, int channels, const Eigen::MatrixBase<Derived>& eigenMat)
            : offsetRow_(0), offsetCol_(0), rows_(rows), cols_(cols), channels_(channels),format_(IMAGE_FORMAT_NONE) {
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
                dataPtr_ = std::make_shared<DataImpl<uint8_t>>(cols, rows, channels, eigenMat);
            else if (depth_ == CV_16S)
                dataPtr_ = std::make_shared<DataImpl<int16_t>>(cols, rows, channels, eigenMat);
            else if (depth_ == CV_32S)
                dataPtr_ = std::make_shared<DataImpl<int32_t>>(cols, rows, channels, eigenMat);
            else if (depth_ == CV_32F)
                dataPtr_ = std::make_shared<DataImpl<float>>(cols, rows, channels, eigenMat);
            else
                dataPtr_ = std::make_shared<DataImpl<double>>(cols, rows, channels, eigenMat);

            step_ = static_cast<int>(cols * channels * DepthSize(depth_));
        }

        // Adopt an externally owned 8-bit interleaved buffer without copying.
        // Accepted channel counts match the formats Mat can represent:
        // 1 (Y8), 3 (RGB24) and 4 (RGBA).  The buffer's owner is moved into
        // the Mat, so the pixels stay alive for as long as any Mat view does.
        static Mat Adopt(ImageBuffer&& buf) {
            Mat result;
            if (!buf.Valid())
                return result;
            if (buf.channels != 1 && buf.channels != 3 && buf.channels != 4)
                return result;

            const size_t rowBytes = ImageBuffer::TightStride(buf.width, buf.channels);
            const size_t stride = buf.stride ? buf.stride : rowBytes;
            if (stride > static_cast<size_t>(std::numeric_limits<int>::max()))
                return result;

            int format = IMAGE_FORMAT_RGBA;
            if (buf.channels == 1)
                format = IMAGE_FORMAT_Y8;
            else if (buf.channels == 3)
                format = IMAGE_FORMAT_RGB24;

            result.offsetRow_ = 0;
            result.offsetCol_ = 0;
            result.rows_ = buf.height;
            result.cols_ = buf.width;
            result.channels_ = buf.channels;
            result.depth_ = CV_8U;
            result.format_ = format;
            result.step_ = static_cast<int>(stride);
            result.dataPtr_ = std::make_shared<DataExternal<uint8_t>>(
                buf.data, buf.size, stride, buf.width, buf.height, buf.channels,
                std::move(buf.owner));

            buf.data = nullptr;
            buf.size = 0;
            buf.stride = 0;
            buf.width = 0;
            buf.height = 0;
            buf.channels = 0;
            return result;
        }

        // Shallow copy constructor (shares data)
        Mat(const Mat& other) = default;

        // ROI constructor (submatrix, shares data with parent)
        Mat(const Mat& parent, int row_start, int row_end, int col_start, int col_end)
            : dataPtr_(parent.dataPtr_),
            offsetRow_(parent.offsetRow_ + row_start),
            offsetCol_(parent.offsetCol_ + col_start),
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
        Mat Clone() const {
            if (Empty()) return Mat();
            if (Format::IsYUVFormat(format_)) {
                // YUV/YUVA planar & packed buffers are flat blobs of
                // CalculateImageSize() bytes: copy them wholesale instead of
                // row-wise.  Requires a continuous source (a planar sub-rect
                // of an ROI view has no meaningful byte layout).
                // Error policy (image.h must stay free of custom includes):
                // trap in debug via assert, degrade to an empty Mat in
                // release 鈥?callers must check Empty() after Clone().
                if (offsetRow_ != 0 || offsetCol_ != 0) {
                    assert(false && "Mat::clone: YUV clone requires a continuous source");
                    return Mat();
                }
                unsigned actual = Format::CalculateImageSize(
                    static_cast<unsigned>(cols_), static_cast<unsigned>(rows_), format_);
                if (actual == 0) {
                    assert(false && "Mat::clone: unsupported YUV format");
                    return Mat();
                }
                Mat result;
                result.rows_ = rows_;
                result.cols_ = cols_;
                result.channels_ = static_cast<int>(FormatChannels(format_));
                result.format_ = format_;
                result.depth_ = static_cast<int>(FormatDepth(format_));
                int allocCh = YuvAllocChannels(cols_, rows_, format_);
                result.dataPtr_ = AllocOwned(cols_, rows_, allocCh, CV_8U, false);
                result.step_ = static_cast<int>(cols_ * result.channels_ * DepthSize(result.depth_));
                std::memcpy(result.dataPtr_->Ptr(), dataPtr_->Ptr(), actual);
                return result;
            }

            // Non-YUV formats whose real pixel buffer is smaller than the
            // interleaved matrix size (Y16, BAYER16, RGB565, ...): copy the
            // exact format byte count instead of rows*step bytes.  The row
            // loop below would otherwise read past the source allocation.
            const size_t actualBytes = FormatByteSize(cols_, rows_, format_);
            const size_t matrixBytes = MatrixByteSize(cols_, rows_, channels_, depth_);
            if (actualBytes != 0 && actualBytes != matrixBytes)
            {
                if (offsetRow_ != 0 || offsetCol_ != 0)
                {
                    assert(false && "Mat::clone: non-dense clone requires a continuous source");
                    return Mat();
                }
                Mat result(cols_, rows_, static_cast<ImgFormat>(format_));
                if (result.Empty() || result.dataPtr_->ByteSize() < actualBytes)
                {
                    assert(false && "Mat::clone: unable to allocate non-dense copy");
                    return Mat();
                }
                std::memcpy(result.dataPtr_->Ptr(), dataPtr_->Ptr(), actualBytes);
                return result;
            }

            // Dense interleaved layout.  A continuous source is one memcpy;
            // only ROI views need the per-row loop.
            const size_t rowBytes =
                static_cast<size_t>(cols_) * channels_ * DepthSize(depth_);
            const uint8_t* srcBase = static_cast<const uint8_t*>(dataPtr_->Ptr());
            Mat result;
            result.rows_ = rows_;
            result.cols_ = cols_;
            result.channels_ = channels_;
            result.depth_ = depth_;
            result.format_ = format_;
            result.step_ = static_cast<int>(rowBytes);
            result.dataPtr_ = AllocOwned(cols_, rows_, channels_, depth_, false);
            uint8_t* dstBase = static_cast<uint8_t*>(result.dataPtr_->Ptr());

            if (IsContinuous()) {
                std::memcpy(dstBase, srcBase, rowBytes * static_cast<size_t>(rows_));
                return result;
            }

            const size_t elemSz = DepthSize(depth_);
            for (int i = 0; i < rows_; ++i) {
                const uint8_t* srcRow = srcBase + (offsetRow_ + i) * step_ +
                    offsetCol_ * channels_ * elemSz;
                uint8_t* dstRow = dstBase + i * result.step_;
                std::memcpy(dstRow, srcRow, rowBytes);
            }
            return result;
        }

        void CopyTo(Mat& dst) const {
            dst = Clone();
        }

        // ----- Element access with channel support -----
        template<typename T>
        T& At(int row, int col, int channel = 0) {
            assert(!Empty());
            assert(row >= 0 && row < rows_);
            assert(col >= 0 && col < cols_);
            assert(channel >= 0 && channel < channels_);
            // Optional: check type consistency
            assert((std::is_same<T, uint8_t>::value && Depth() == CV_8U) ||
                (std::is_same<T, int16_t>::value && Depth() == CV_16S) ||
                (std::is_same<T, int32_t>::value && Depth() == CV_32S) ||
                (std::is_same<T, float>::value && Depth() == CV_32F) ||
                (std::is_same<T, double>::value && Depth() == CV_64F));
            size_t elemSz = DepthSize(depth_);
            uint8_t* base = static_cast<uint8_t*>(dataPtr_->Ptr());
            size_t offset = (offsetRow_ + row) * step_ +
                (offsetCol_ + col) * channels_ * elemSz +
                channel * elemSz;
            return *reinterpret_cast<T*>(base + offset);
        }

        template<typename T>
        const T& At(int row, int col, int channel = 0) const {
            return const_cast<Mat*>(this)->At<T>(row, col, channel);
        }

        // Row pointer (points to the first channel of the first pixel in the row)
        template<typename T>
        T* ptr(int row) {
            return &At<T>(row, 0, 0);
        }

        template<typename T>
        const T* ptr(int row) const {
            return &At<T>(row, 0, 0);
        }
        unsigned char* Data() {
            return &At<unsigned char>(0, 0, 0);
        }
        // ----- Properties -----
        int Rows() const { return rows_; }
        int Cols() const { return cols_; }
        int Channels() const { return channels_; }
        int Format() const { return format_; }
        int Depth() const { return depth_;}
        int Step() const { return step_; }
        bool Empty() const { return rows_ == 0 || cols_ == 0 || !dataPtr_; }
        int Total() const { return rows_ * cols_; }
        bool IsContinuous() const {
            return offsetRow_ == 0 && offsetCol_ == 0 &&
                dataPtr_ != nullptr &&
                step_ == static_cast<int>(cols_ * channels_ * DepthSize(depth_)) &&
                rows_ == dataPtr_->Rows() &&
                cols_ == dataPtr_->Cols();
        }
        size_t ElemSize() const { return dataPtr_ ? dataPtr_->ElemSize() : 0; }

        // ----- Access underlying Eigen matrix (only if continuous and correct type) -----
        template <typename T>
        Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> &GetEigenMatrix()
        {
            assert(!Empty());
            assert((std::is_same<T, uint8_t>::value && depth_ == CV_8U) ||
                   (std::is_same<T, int16_t>::value && depth_ == CV_16S) ||
                   (std::is_same<T, int32_t>::value && depth_ == CV_32S) ||
                   (std::is_same<T, float>::value && depth_ == CV_32F) ||
                    (std::is_same<T, double>::value && depth_ == CV_64F));
            assert(IsContinuous());
            assert(dataPtr_->IsEigenBacked());
            return static_cast<DataImpl<T> *>(dataPtr_.get())->data;
        }
    };

    // ========================================================================
    // Image I/O 鈥?high-level read / write / probe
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

    /** @brief Deep-copy an image (equivalent to Mat::Clone()). */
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
    int ImConvertColorSpace(Mat src, Mat dst, MatCsTransFlags flags);

    // ========================================================================
    // Low-level I/O 鈥?raw buffers (for YUV, RAW, and other non-RGB formats)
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
    int ImConvertFormat(int width, int height, int srcFormat, unsigned char* src,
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

    // ========================================================================
    // HDR <-> SDR conversion
    // ========================================================================

    /**
     * @brief Tone map PQ/HLG 16-bit HDR to 8-bit SDR.
     *
     * src must be an ImageBuffer with bitDepth 9..16 and 3 or 4 channels.
     * color.transferCode selects the transfer: 16 (PQ) or 18 (HLG).
     * When dst is empty it is allocated as 8-bit RGB24/RGBA matching
     * src.channels; otherwise it must already match that layout.
     *
     * @param src    Source PQ/HLG samples.
     * @param color  Source color description (NCLX transfer/primaries).
     * @param dst    [out] Destination 8-bit SDR image.
     * @return IMAGE_ERROR_OK on success, negative error code on failure.
     */
    int ImHdr2Sdr(const ImageBuffer& src, const ImageColorInfo& color,
                  ImageBuffer& dst);
    int ImHdr2Sdr(const ImageBuffer& src, const ImageColorInfo& color,
                  ImageBuffer& dst, const ImageHdr::ToneMapOptions& options);

    /**
     * @brief Convert 8-bit sRGB/BT.709 SDR to packed HDR10 PQ10.
     *
     * dst holds 3 uint16 little-endian samples per pixel (values 0..1023,
     * bitDepth 10). When dst is empty it is allocated; otherwise it must
     * already be a 10-bit, 3-channel buffer of the same size. If dstColor is
     * non-null it receives NCLX PQ/BT.2020 metadata suitable for
     * HeifWriteHdrAvif().
     *
     * @param src       Source 8-bit SDR image (1, 3 or 4 channels).
     * @param dst       [out] Packed PQ10 image.
     * @param dstColor  [out] Optional color metadata.
     * @return IMAGE_ERROR_OK on success, negative error code on failure.
     */
    int ImSdr2Hdr(const ImageBuffer& src, ImageBuffer& dst,
                  ImageColorInfo* dstColor = nullptr);
    int ImSdr2Hdr(const ImageBuffer& src, ImageBuffer& dst,
                  ImageColorInfo* dstColor,
                  const ImageHdr::Sdr2HdrOptions& options);

    int ImWatermark(const ImageBuffer& src, ImageBuffer& dst,
                    const ImageProcess::WatermarkOptions& options);

    int ImWatermark(ImageBuffer& image,
                    const ImageProcess::WatermarkOptions& options);
};
#endif
