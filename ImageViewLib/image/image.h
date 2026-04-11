
#ifndef IMAGE_DEF_H
#define IMAGE_DEF_H

#include <Eigen/Dense>
#include <memory>
#include <cstring>
#include <cassert>
#include <stdexcept>
#include <iostream>
namespace NsImage
{
    enum MatType {
        CV_8U = 0,   // uint8_t
        CV_32S = 1,   // int32_t
        CV_32F = 2,   // float
        CV_64F = 3    // double
    };
    typedef struct _Rect
    {
        int x;
        int y;
        int w;
        int h;
    }Rect;
    inline size_t MatTypeSize(int type) {
        switch (type) {
        case CV_8U:  return sizeof(uint8_t);
        case CV_32S: return sizeof(int32_t);
        case CV_32F: return sizeof(float);
        case CV_64F: return sizeof(double);
        default:     return 0;
        }
    }

    class Mat {
    private:
        struct DataBase {
            virtual ~DataBase() = default;
            virtual DataBase* clone() const = 0;
            virtual void* ptr() = 0;
            virtual const void* ptr() const = 0;
            virtual int type() const = 0;
            virtual int rows() const = 0;
            virtual int cols() const = 0;
            virtual size_t typeSize() const = 0;
        };

        template<typename T>
        struct DataImpl : public DataBase {
            Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> data;
            DataImpl(int rows, int cols) : data(rows, cols) {
                data.setZero();
            }
            DataImpl(const Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>& mat) : data(mat) {}

            DataBase* clone() const override {
                return new DataImpl<T>(data);
            }

            void* ptr() override { return data.data(); }
            const void* ptr() const override { return data.data(); }

            int type() const override {
                if (std::is_same<T, uint8_t>::value) return CV_8U;
                if (std::is_same<T, int32_t>::value) return CV_32S;
                if (std::is_same<T, float>::value)   return CV_32F;
                if (std::is_same<T, double>::value)  return CV_64F;
                return -1;
            }

            int rows() const override { return static_cast<int>(data.rows()); }
            int cols() const override { return static_cast<int>(data.cols()); }
            size_t typeSize() const override { return sizeof(T); }
        };

        std::shared_ptr<DataBase> data_ptr;
        int offset_rows;
        int offset_cols;
        int rows_;
        int cols_;
        int step_;
    public:
        Mat() : data_ptr(nullptr), offset_rows(0), offset_cols(0), rows_(0), cols_(0), step_(0) {}

        Mat(int rows, int cols, int type)
            : offset_rows(0), offset_cols(0), rows_(rows), cols_(cols) {
            if (type == CV_8U)
                data_ptr = std::make_shared<DataImpl<uint8_t>>(rows, cols);
            else if (type == CV_32S)
                data_ptr = std::make_shared<DataImpl<int32_t>>(rows, cols);
            else if (type == CV_32F)
                data_ptr = std::make_shared<DataImpl<float>>(rows, cols);
            else if (type == CV_64F)
                data_ptr = std::make_shared<DataImpl<double>>(rows, cols);
            else
                throw std::runtime_error("Unsupported MatType");
            step_ = cols * MatTypeSize(type);
        }

        Mat(const Mat& other) = default;

        Mat(const Mat& parent, int row_start, int row_end, int col_start, int col_end)
            : data_ptr(parent.data_ptr),
            offset_rows(parent.offset_rows + row_start),
            offset_cols(parent.offset_cols + col_start),
            rows_(row_end - row_start),
            cols_(col_end - col_start),
            step_(parent.step_) {
            assert(row_start >= 0 && row_end <= parent.rows_ &&
                col_start >= 0 && col_end <= parent.cols_);
        }

        Mat& operator=(const Mat& other) = default;

        Mat clone() const {
            if (empty()) return Mat();
            Mat result(rows_, cols_, type());
            size_t elem_sz = elemSize();
            const uint8_t* src_base = static_cast<const uint8_t*>(data_ptr->ptr());
            uint8_t* dst_base = static_cast<uint8_t*>(result.data_ptr->ptr());
            for (int i = 0; i < rows_; ++i) {
                const uint8_t* src_row = src_base + (offset_rows + i) * step_ + offset_cols * elem_sz;
                uint8_t* dst_row = dst_base + i * result.step_;
                std::memcpy(dst_row, src_row, cols_ * elem_sz);
            }
            return result;
        }

        void copyTo(Mat& dst) const {
            dst = clone();
        }

        void create(int rows, int cols, int type) {
            if (!empty() && data_ptr.use_count() == 1 &&
                rows_ == rows && cols_ == cols && this->type() == type &&
                offset_rows == 0 && offset_cols == 0) {
                return;
            }
            *this = Mat(rows, cols, type);
        }

        template<typename T>
        T& at(int row, int col) {
            assert(!empty());
            assert(row >= 0 && row < rows_);
            assert(col >= 0 && col < cols_);
            assert((std::is_same<T, uint8_t>::value && type() == CV_8U) ||
                (std::is_same<T, int32_t>::value && type() == CV_32S) ||
                (std::is_same<T, float>::value && type() == CV_32F) ||
                (std::is_same<T, double>::value && type() == CV_64F));
            size_t elem_sz = elemSize();
            uint8_t* base = static_cast<uint8_t*>(data_ptr->ptr());
            uint8_t* addr = base + (offset_rows + row) * step_ + (offset_cols + col) * elem_sz;
            return *reinterpret_cast<T*>(addr);
        }

        template<typename T>
        const T& at(int row, int col) const {
            return const_cast<Mat*>(this)->at<T>(row, col);
        }

        template<typename T>
        T* ptr(int row) {
            return &at<T>(row, 0);
        }

        template<typename T>
        const T* ptr(int row) const {
            return &at<T>(row, 0);
        }

        int rows() const { return rows_; }
        int cols() const { return cols_; }
        int type() const { return data_ptr ? data_ptr->type() : -1; }
        int step() const { return step_; }
        bool empty() const { return rows_ == 0 || cols_ == 0 || !data_ptr; }
        int total() const { return rows_ * cols_; }
        bool isContinuous() const {
            return offset_rows == 0 && offset_cols == 0 &&
                rows_ == (data_ptr ? data_ptr->rows() : 0) &&
                cols_ == (data_ptr ? data_ptr->cols() : 0);
        }
        size_t elemSize() const { return data_ptr ? data_ptr->typeSize() : 0; }

        template<typename T>
        Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>& getEigenMatrix() {
            assert(!empty());
            assert((std::is_same<T, uint8_t>::value && type() == CV_8U) ||
                (std::is_same<T, int32_t>::value && type() == CV_32S) ||
                (std::is_same<T, float>::value && type() == CV_32F) ||
                (std::is_same<T, double>::value && type() == CV_64F));
            assert(isContinuous());
            return static_cast<DataImpl<T>*>(data_ptr.get())->data;
        }
    };
#ifdef __cplusplus
    extern "C" {
#endif
        Mat ImRead(std::string path, int flags);
        void ImWrite(std::string path, Mat image, int flags);
        Mat ImCopy(Mat image);
        Mat ImClip(Mat image, int width, int height);
        Mat ImFlip(Mat image);
        int ImSplit(Mat image, Mat& out, int channels);
        Mat ImMerge(Mat image0, Mat image1);
        Mat ImResize(Mat image, int width, int height, int algrithm);
        Mat ImConvol(Mat image, Mat kernel);
        Mat ImShrink(Mat image, int BorderSize);
        Mat ImExpand(Mat image, int BorderSize);
#ifdef __cplusplus
    }
#endif
}
#endif