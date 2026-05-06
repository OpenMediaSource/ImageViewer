#ifndef IMAGE_CS_TRANS_H
#define IMAGE_CS_TRANS_H
#include <Eigen/Dense>
#include <Eigen/Geometry>
#include <cmath>
#include <vector>
#include <iostream>
/**
 * RGB to XYZ Color Space Conversion using Eigen Library
 *
 * This implementation uses sRGB color space (ITU-R BT.709) with D65 illuminant
 * Reference: IEC 61966-2-1:1999
 *
 * Uses Eigen's matrix operations for efficient vectorized computations
 */

class RGBToXYZConverter
{
public:
        /**
         * Constructor: Initialize transformation matrices and gamma parameters
         */
        RGBToXYZConverter();
        /**
         * Apply inverse gamma correction to a single component (sRGB to linear)
         *
         * @param component sRGB component value in range [0, 1]
         * @return Linearized component value
         */
        double inverseGammaCorrection(double component) const;

        /**
         * Apply gamma correction (linear to sRGB)
         *
         * @param component Linear component value
         * @return Gamma-corrected component in range [0, 1]
         */
        double gammaCorrection(double component) const;

        /**
         * Convert RGB to XYZ using Eigen vectors (double precision)
         *
         * @param rgb RGB color vector with values in [0, 1]
         * @return XYZ tristimulus values as Eigen Eigen::Vector3d
         */
        Eigen::Vector3d rgbToXYZ(const Eigen::Vector3d &rgb) const;

        /**
         * Convert RGB to XYZ using Eigen vectors (single precision)
         *
         * @param rgb RGB color vector with values in [0, 1]
         * @return XYZ tristimulus values as Eigen Eigen::Vector3f
         */
        Eigen::Vector3f rgbToXYZ(const Eigen::Vector3f &rgb) const;

        /**
         * Convert RGB to XYZ with 8-bit integer components (0-255)
         *
         * @param r Red component (0-255)
         * @param g Green component (0-255)
         * @param b Blue component (0-255)
         * @return XYZ tristimulus values as Eigen Eigen::Vector3d
         */
        Eigen::Vector3d rgbToXYZ(uint8_t r, uint8_t g, uint8_t b) const;
        /**
         * Convert multiple RGB pixels to XYZ in image (matrix form)
         * Each row represents one pixel, columns are RGB channels
         *
         * @param rgbMatrix Nx3 matrix where each row is an RGB pixel
         * @return Nx3 matrix where each row is XYZ values
         */
        Eigen::MatrixXd vecConvert(const Eigen::MatrixXd &rgbMatrix) const;
        /**
         * Convert XYZ back to RGB (inverse transformation)
         *
         * @param xyz XYZ tristimulus values
         * @return RGB color values in [0, 1] range
         */
        Eigen::Vector3d xyzToRGB(const Eigen::Vector3d &xyz) const;
        /**
         * Get the transformation matrix (read-only)
         *
         * @return Constant reference to the sRGB->XYZ matrix
         */
        const Eigen::Matrix3d &getTransformMatrix() const;

        /**
         * image convert using Eigen's array operations (optimized version)
         *
         * @param rgb Pointer to RGB data (interleaved RGBRGBRGB...)
         * @param numPixels Number of pixels to convert
         * @param xyz Output buffer for XYZ data (must be pre-allocated)
         */
        void vecConvertOptimized(const float *rgb, size_t numPixels, float *xyz) const;

private:
        Eigen::Matrix3d sRGB_to_XYZ_; // sRGB to XYZ transformation matrix
        Eigen::Matrix3d XYZ_to_sRGB_; // XYZ to sRGB inverse transformation
        // Gamma correction parameters
        double gamma_threshold_;
        double gamma_slope_;
        double gamma_exponent_;
        double gamma_offset_;
        double gamma_scale_;

        // Inverse gamma parameters
        double inv_gamma_threshold_;
        double inv_gamma_slope_;
        double inv_gamma_exponent_;
        double inv_gamma_offset_;
        double inv_gamma_scale_;
};
#endif // IMAGE_CS_TRANS_H
