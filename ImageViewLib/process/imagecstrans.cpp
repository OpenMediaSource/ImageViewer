
#include "imagecstrans.h"
#include <cassert>
#if 0
// Example usage and demonstration
int main() {
    // Initialize converter
    RGBToXYZConverter converter;
    
    // Example 1: Single pixel conversion using Eigen vectors
    std::cout << "=== Example 1: Single Pixel Conversion ===" << std::endl;
    Eigen::Eigen::Vector3d rgb(0.5, 0.3, 0.8);
    Eigen::Eigen::Vector3d xyz = converter.rgbToXYZ(rgb);
    
    std::cout << "RGB: " << rgb.transpose() << std::endl;
    std::cout << "XYZ: " << xyz.transpose() << std::endl;
    std::cout << std::endl;
    
    // Example 2: 8-bit integer input
    std::cout << "=== Example 2: 8-bit Integer Input ===" << std::endl;
    uint8_t r = 128, g = 76, b = 204;
    Eigen::Eigen::Vector3d xyz2 = converter.rgbToXYZ(r, g, b);
    std::cout << "RGB (" << (int)r << ", " << (int)g << ", " << (int)b << ")" << std::endl;
    std::cout << "XYZ: " << xyz2.transpose() << std::endl;
    std::cout << std::endl;
    
    // Example 3: image conversion of multiple pixels
    std::cout << "=== Example 3: image Conversion ===" << std::endl;
    Eigen::MatrixXd rgbImage(5, 3);
    rgbImage << 1.0, 0.0, 0.0,   // Pure red
                0.0, 1.0, 0.0,   // Pure green
                0.0, 0.0, 1.0,   // Pure blue
                1.0, 1.0, 1.0,   // White
                0.0, 0.0, 0.0;   // Black
    
    Eigen::MatrixXd xyzimage = converter.vecConvert(rgbImage);
    
    for (int i = 0; i < rgbImage.rows(); ++i) {
        std::cout << "RGB: " << rgbImage.row(i) << " -> XYZ: " << xyzBatch.row(i) << std::endl;
    }
    std::cout << std::endl;
    
    // Example 4: Round-trip conversion (RGB -> XYZ -> RGB)
    std::cout << "=== Example 4: Round-trip Conversion ===" << std::endl;
    Eigen::Eigen::Vector3d original(0.6, 0.4, 0.2);
    Eigen::Eigen::Vector3d converted = converter.rgbToXYZ(original);
    Eigen::Eigen::Vector3d recovered = converter.xyzToRGB(converted);
    
    std::cout << "Original:  " << original.transpose() << std::endl;
    std::cout << "XYZ:       " << converted.transpose() << std::endl;
    std::cout << "Recovered: " << recovered.transpose() << std::endl;
    std::cout << "Error:     " << (original - recovered).norm() << std::endl;
    std::cout << std::endl;
    
    // Example 5: Optimized image conversion with raw pointers
    std::cout << "=== Example 5: Optimized image Conversion ===" << std::endl;
    const size_t numPixels = 10;
    std::vector<float> rgbData(numPixels * 3);
    std::vector<float> xyzData(numPixels * 3);
    
    // Initialize test data
    for (size_t i = 0; i < numPixels; ++i) {
        rgbData[i*3 + 0] = static_cast<float>(i) / numPixels;
        rgbData[i*3 + 1] = static_cast<float>(numPixels - i) / numPixels;
        rgbData[i*3 + 2] = 0.5f;
    }
    
    converter.vecConvertOptimized(rgbData.data(), numPixels, xyzData.data());
    
    // Display results
    for (size_t i = 0; i < numPixels; ++i) {
        std::cout << "Pixel " << i << ": RGB(" 
                  << rgbData[i*3+0] << ", " << rgbData[i*3+1] << ", " << rgbData[i*3+2] << ") -> XYZ("
                  << xyzData[i*3+0] << ", " << xyzData[i*3+1] << ", " << xyzData[i*3+2] << ")" << std::endl;
    }
    
    // Example 6: Using the transformation matrix directly
    std::cout << std::endl << "=== Example 6: Matrix Operations ===" << std::endl;
    RGBToXYZConverter::Eigen::Matrix3d transform = converter.getTransformMatrix();
    std::cout << "sRGB to XYZ Transformation Matrix:" << std::endl;
    std::cout << transform << std::endl;
    
    // Alternative: Direct matrix multiplication for linear RGB
    Eigen::Eigen::Vector3d linearRGB(0.5, 0.3, 0.8);
    Eigen::Eigen::Vector3d xyz_direct = transform * linearRGB;
    std::cout << "\nDirect XYZ calculation (no gamma): " << xyz_direct.transpose() << std::endl;
    
    return 0;
}
#endif
RGBToXYZConverter::RGBToXYZConverter()
{
	// Transformation matrix: sRGB to XYZ (D65 white point)
	// Based on IEC 61966-2-1:1999 standard
	sRGB_to_XYZ_ << 0.4124564, 0.3575761, 0.1804375,
		0.2126729, 0.7151522, 0.0721750,
		0.0193339, 0.1191920, 0.9503041;

	// Inverse transformation: XYZ to sRGB
	XYZ_to_sRGB_ = sRGB_to_XYZ_.inverse();

	// Gamma correction parameters for sRGB
	gamma_threshold_ = 0.04045;
	gamma_slope_ = 12.92;
	gamma_exponent_ = 2.4;
	gamma_offset_ = 0.055;
	gamma_scale_ = 1.055;

	// Inverse gamma parameters
	inv_gamma_threshold_ = 0.0031308;
	inv_gamma_slope_ = 12.92;
	inv_gamma_exponent_ = 1.0 / 2.4;
	inv_gamma_offset_ = 0.055;
	inv_gamma_scale_ = 1.055;
}
double RGBToXYZConverter::inverseGammaCorrection(double component) const
{
	if (component <= gamma_threshold_)
	{
		return component / gamma_slope_;
	}
	else
	{
		return std::pow((component + gamma_offset_) / gamma_scale_, gamma_exponent_);
	}
}

/**
 * Apply gamma correction (linear to sRGB)
 *
 * @param component Linear component value
 * @return Gamma-corrected component in range [0, 1]
 */
double RGBToXYZConverter::gammaCorrection(double component) const
{
	if (component <= inv_gamma_threshold_)
	{
		return inv_gamma_slope_ * component;
	}
	else
	{
		return inv_gamma_scale_ * std::pow(component, inv_gamma_exponent_) - inv_gamma_offset_;
	}
}

Eigen::Vector3d RGBToXYZConverter::rgbToXYZ(const Eigen::Vector3d &rgb) const
{
	// Apply inverse gamma correction to each component
	Eigen::Vector3d linearRGB;
	linearRGB(0) = inverseGammaCorrection(rgb(0));
	linearRGB(1) = inverseGammaCorrection(rgb(1));
	linearRGB(2) = inverseGammaCorrection(rgb(2));

	// Transform to XYZ using matrix multiplication
	return sRGB_to_XYZ_ * linearRGB;
}

Eigen::Vector3f RGBToXYZConverter::rgbToXYZ(const Eigen::Vector3f &rgb) const
{
	// Convert to double for gamma correction, then back to float
	Eigen::Vector3d rgb_d = rgb.cast<double>();
	Eigen::Vector3d result = rgbToXYZ(rgb_d);
	return result.cast<float>();
}

Eigen::Vector3d RGBToXYZConverter::rgbToXYZ(uint8_t r, uint8_t g, uint8_t b) const
{
	// Normalize to [0, 1] range
	Eigen::Vector3d rgb;
	rgb << r / 255.0, g / 255.0, b / 255.0;
	return rgbToXYZ(rgb);
}

Eigen::MatrixXd RGBToXYZConverter::vecConvert(const Eigen::MatrixXd &rgbMatrix) const
{
	// Validate input dimensions
	assert(rgbMatrix.cols() == 3 && "RGB matrix must have 3 columns");

	// Linearize each RGB row
	Eigen::MatrixXd linearRGB = rgbMatrix;
	for (int i = 0; i < linearRGB.rows(); ++i)
	{
		linearRGB(i, 0) = inverseGammaCorrection(linearRGB(i, 0));
		linearRGB(i, 1) = inverseGammaCorrection(linearRGB(i, 1));
		linearRGB(i, 2) = inverseGammaCorrection(linearRGB(i, 2));
	}

	// Transform all pixels at once using matrix multiplication
	// Each row is transformed by the same matrix
	return linearRGB * sRGB_to_XYZ_.transpose();
}

Eigen::Vector3d RGBToXYZConverter::xyzToRGB(const Eigen::Vector3d &xyz) const
{
	// Convert XYZ to linear RGB
	Eigen::Vector3d linearRGB = XYZ_to_sRGB_ * xyz;

	// Apply gamma correction
	Eigen::Vector3d rgb;
	rgb(0) = gammaCorrection(linearRGB(0));
	rgb(1) = gammaCorrection(linearRGB(1));
	rgb(2) = gammaCorrection(linearRGB(2));

	// Clamp to valid range [0, 1]
	return rgb.cwiseMax(0.0).cwiseMin(1.0);
}

const Eigen::Matrix3d &RGBToXYZConverter::getTransformMatrix() const
{
	return sRGB_to_XYZ_;
}

void RGBToXYZConverter::vecConvertOptimized(const float *rgb, size_t numPixels, float *xyz) const
{
	// Process in blocks for better cache efficiency
	const size_t blockSize = 1024;

	for (size_t i = 0; i < numPixels; i += blockSize)
	{
		size_t currentBlock = std::min(blockSize, numPixels - i);

		// Map RGB data to Eigen matrix
		Eigen::Map<const Eigen::Matrix<float, Eigen::Dynamic, 3, Eigen::RowMajor>>
			rgbBlock(rgb + i * 3, currentBlock, 3);

		// Convert to double for gamma correction
		Eigen::MatrixXd rgbBlock_d = rgbBlock.cast<double>();

		// Linearize
		Eigen::MatrixXd linearRGB(currentBlock, 3);
		for (size_t j = 0; j < currentBlock; ++j)
		{
			linearRGB(j, 0) = inverseGammaCorrection(rgbBlock_d(j, 0));
			linearRGB(j, 1) = inverseGammaCorrection(rgbBlock_d(j, 1));
			linearRGB(j, 2) = inverseGammaCorrection(rgbBlock_d(j, 2));
		}

		// Transform to XYZ
		Eigen::MatrixXd xyzBlock = linearRGB * sRGB_to_XYZ_.transpose();

		// Copy back to output buffer
		for (size_t j = 0; j < currentBlock; ++j)
		{
			xyz[(i + j) * 3 + 0] = static_cast<float>(xyzBlock(j, 0));
			xyz[(i + j) * 3 + 1] = static_cast<float>(xyzBlock(j, 1));
			xyz[(i + j) * 3 + 2] = static_cast<float>(xyzBlock(j, 2));
		}
	}
}