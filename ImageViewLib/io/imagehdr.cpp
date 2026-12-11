#include "imagehdr.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <utility>
#include <vector>

#include "log.h"
#include "stb_image.h"

#ifdef HAS_LIBHEIF
#ifdef HAS_LIBHEIF_BUNDLED
#include <api/libheif/heif.h>
#else
#include <libheif/heif.h>
#endif
#endif

namespace ImageHdr
{
namespace
{

// PQ (SMPTE ST 2084) constants.
const float kPqM1 = 2610.0f / 16384.0f;
const float kPqM2 = 2523.0f / 32.0f;
const float kPqC1 = 3424.0f / 4096.0f;
const float kPqC2 = 2413.0f / 128.0f;
const float kPqC3 = 2392.0f / 128.0f;

// HLG (ITU-R BT.2100) constants.
const float kHlgA = 0.17883277f;
const float kHlgB = 0.28466892f;
const float kHlgC = 0.55991073f;
const float kHlgGamma = 1.2f;
const float kHlgReferencePeak = 1000.0f;

// BT.2020 / BT.709 luma coefficients.
const float kLuma2020R = 0.2627f;
const float kLuma2020G = 0.6780f;
const float kLuma2020B = 0.0593f;
const float kLuma709R = 0.2126f;
const float kLuma709G = 0.7152f;
const float kLuma709B = 0.0722f;

// Radiance convention: 1.0 is diffuse white.
const float kRadianceWhiteNits = 100.0f;

const float kMaxNits = 10000.0f;

const char* const kDefaultConfigFile = "imageConfig.txt";
const char* const kEnvTonemap = "IMAGE_HDR_TONEMAP";
const char* const kEnvTargetNits = "IMAGE_HDR_TARGET_NITS";
const char* const kEnvSourcePeakNits = "IMAGE_HDR_SOURCE_PEAK_NITS";
const char* const kEnvExposure = "IMAGE_HDR_EXPOSURE";
const char* const kConfigTonemap = "hdrtonemap";
const char* const kConfigTargetNits = "hdrtargetnits";
const char* const kConfigSourcePeakNits = "hdrsourcepeaknits";
const char* const kConfigExposure = "hdrexposure";

float ClampF(float value, float low, float high)
{
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

std::string TrimLower(const std::string& text)
{
    std::string v;
    v.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i)
        v += static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));

    const size_t begin = v.find_first_not_of(" \t\r\n");
    const size_t end = v.find_last_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return std::string();
    return v.substr(begin, end - begin + 1);
}

bool ParseBool(const std::string& text, int& value)
{
    const std::string v = TrimLower(text);
    if (v == "1" || v == "true" || v == "on" || v == "yes")
    {
        value = 1;
        return true;
    }
    if (v == "0" || v == "false" || v == "off" || v == "no")
    {
        value = 0;
        return true;
    }
    return false;
}

bool ParseOperator(const std::string& text, int& value)
{
    const std::string v = TrimLower(text);
    if (v == "bt2390" || v == "2390" || v == "0")
    {
        value = TONEMAP_BT2390;
        return true;
    }
    if (v == "reinhard" || v == "1")
    {
        value = TONEMAP_REINHARD;
        return true;
    }
    if (v == "none" || v == "off")
    {
        value = TONEMAP_NONE;
        return true;
    }
    return false;
}

bool ParseFloat(const std::string& text, float& value)
{
    const std::string v = TrimLower(text);
    if (v.empty())
        return false;
    char* end = nullptr;
    const float parsed = std::strtof(v.c_str(), &end);
    if (end == v.c_str() || *end != '\0' || !std::isfinite(parsed))
        return false;
    value = parsed;
    return true;
}

const std::vector<std::pair<std::string, std::string>>& ConfigEntries()
{
    static const std::vector<std::pair<std::string, std::string>> entries = []() {
        std::vector<std::pair<std::string, std::string>> result;
        std::ifstream file(kDefaultConfigFile);
        if (!file.is_open())
            return result;

        std::string line;
        while (std::getline(file, line))
        {
            const size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            std::string key = TrimLower(line.substr(0, eq));
            std::string value = TrimLower(line.substr(eq + 1));
            if (!key.empty())
                result.emplace_back(std::move(key), std::move(value));
        }
        return result;
    }();
    return entries;
}

bool LookupConfig(const char* key, std::string& value)
{
    const auto& entries = ConfigEntries();
    for (size_t i = 0; i < entries.size(); ++i)
    {
        if (entries[i].first == key)
        {
            value = entries[i].second;
            return true;
        }
    }
    return false;
}

bool LookupSetting(const char* envName, const char* configKey, std::string& value)
{
    const char* env = std::getenv(envName);
    if (env != nullptr && *env != '\0')
    {
        value = env;
        return true;
    }
    return LookupConfig(configKey, value);
}

float HlgInverseOetf(float signal)
{
    const float e = ClampF(signal, 0.0f, 1.0f);
    if (e <= 0.0f)
        return 0.0f;
    if (e <= 0.5f)
        return (e * e) / 3.0f;
    return (std::exp((e - kHlgC) / kHlgA) + kHlgB) / 12.0f;
}

// BT.2100 OOTF applied per channel, using the BT.2020 scene luma for gain.
void HlgSignalToNits(float& r, float& g, float& b, float peakNits)
{
    r = HlgInverseOetf(r);
    g = HlgInverseOetf(g);
    b = HlgInverseOetf(b);

    const float luma = kLuma2020R * r + kLuma2020G * g + kLuma2020B * b;
    if (luma <= 0.0f)
    {
        r = g = b = 0.0f;
        return;
    }
    const float gain = peakNits * std::pow(luma, kHlgGamma - 1.0f);
    r *= gain;
    g *= gain;
    b *= gain;
}

// BT.2390 EETF (also documented in BT.2408 Annex 5) in the PQ domain.
// Black level is 0, so the (1 - E2)^4 black lift is omitted.
float ToneMapBt2390(float nits, float sourcePeakNits, float targetNits)
{
    if (nits <= 0.0f)
        return 0.0f;

    const float pqPeak = NitsToPq(sourcePeakNits);
    if (pqPeak <= 0.0f)
        return nits;

    const float maxLum = ClampF(NitsToPq(targetNits) / pqPeak, 0.0f, 1.0f);
    if (maxLum >= 1.0f)
        return std::min(nits, targetNits);

    const float ks = 1.5f * maxLum - 0.5f;
    if (ks <= 0.0f)
    {
        // Strong compression: the BT.2390 knee would lift black.  Fall back
        // to a monotonic Reinhard curve that still hits the target peak.
        const float x = ClampF(nits / sourcePeakNits, 0.0f, 1.0f);
        return targetNits * (2.0f * x) / (1.0f + x);
    }

    const float e1 = ClampF(NitsToPq(nits) / pqPeak, 0.0f, 1.0f);
    float e2 = e1;
    if (e1 >= ks)
    {
        const float span = 1.0f - ks;
        const float t = (e1 - ks) / span;
        const float t2 = t * t;
        const float t3 = t2 * t;
        e2 = (2.0f * t3 - 3.0f * t2 + 1.0f) * ks
           + (t3 - 2.0f * t2 + t) * span
           + (-2.0f * t3 + 3.0f * t2) * maxLum;
        e2 = ClampF(e2, 0.0f, maxLum);
    }

    return PqToNits(e2 * pqPeak);
}

float ApplyOperator(float nits, float peakNits, const ToneMapOptions& options)
{
    if (options.operatorType == TONEMAP_NONE)
        return nits;
    if (peakNits <= options.targetNits)
        return std::min(nits, options.targetNits);
    if (options.operatorType == TONEMAP_REINHARD)
    {
        const float x = ClampF(nits / peakNits, 0.0f, 1.0f);
        return options.targetNits * (2.0f * x) / (1.0f + x);
    }
    return ToneMapBt2390(nits, peakNits, options.targetNits);
}

uint8_t EncodeSrgb(float linear, float dither)
{
    const float c = ClampF(linear, 0.0f, 1.0f);
    float s;
    if (c <= 0.0031308f)
        s = 12.92f * c;
    else
        s = 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
    s = ClampF(s + dither, 0.0f, 1.0f);
    return static_cast<uint8_t>(s * 255.0f + 0.5f);
}

float Srgb8ToLinear(uint8_t value)
{
    const float s = static_cast<float>(value) / 255.0f;
    if (s <= 0.04045f)
        return s / 12.92f;
    return std::pow((s + 0.055f) / 1.055f, 2.4f);
}

// Linear-light BT.709 -> linear-light BT.2020 primaries.  Matches the GPU
// sdr_to_pq10 shader (k709To2020), which shares this SDR-to-HDR definition.
const float k709To2020[3][3] = {
    { 0.6274040f, 0.3292820f, 0.0433136f },
    { 0.0690970f, 0.9195400f, 0.0113612f },
    { 0.0163916f, 0.0880132f, 0.8955950f }
};

// 8x8 ordered dither (values 0..63) used to break up 10-bit PQ banding.
const float kDither8x8[64] = {
     0.0f, 32.0f,  8.0f, 40.0f,  2.0f, 34.0f, 10.0f, 42.0f,
    48.0f, 16.0f, 56.0f, 24.0f, 50.0f, 18.0f, 58.0f, 26.0f,
    12.0f, 44.0f,  4.0f, 36.0f, 14.0f, 46.0f,  6.0f, 38.0f,
    60.0f, 28.0f, 52.0f, 20.0f, 62.0f, 30.0f, 54.0f, 22.0f,
     3.0f, 35.0f, 11.0f, 43.0f,  1.0f, 33.0f,  9.0f, 41.0f,
    51.0f, 19.0f, 59.0f, 27.0f, 49.0f, 17.0f, 57.0f, 25.0f,
    15.0f, 47.0f,  7.0f, 39.0f, 13.0f, 45.0f,  5.0f, 37.0f,
    63.0f, 31.0f, 55.0f, 23.0f, 61.0f, 29.0f, 53.0f, 21.0f
};

const float kBayer4x4[16] = {
     0.0f / 16.0f,  8.0f / 16.0f,  2.0f / 16.0f, 10.0f / 16.0f,
    12.0f / 16.0f,  4.0f / 16.0f, 14.0f / 16.0f,  6.0f / 16.0f,
     3.0f / 16.0f, 11.0f / 16.0f,  1.0f / 16.0f,  9.0f / 16.0f,
    15.0f / 16.0f,  7.0f / 16.0f, 13.0f / 16.0f,  5.0f / 16.0f
};

float DitherOffset(int x, int y)
{
    const float v = kBayer4x4[(y & 3) * 4 + (x & 3)];
    return (v - 0.5f) / 255.0f;
}

void DecodeHdrSample(const uint16_t* pixel, int channels, float scale,
                     TransferFunction transfer, float hlgPeak,
                     float& r, float& g, float& b)
{
    r = static_cast<float>(pixel[0]) * scale;
    g = static_cast<float>(pixel[1]) * scale;
    b = static_cast<float>(pixel[2]) * scale;

    if (transfer == TRANSFER_PQ)
    {
        r = PqToNits(r);
        g = PqToNits(g);
        b = PqToNits(b);
    }
    else if (transfer == TRANSFER_HLG)
    {
        HlgSignalToNits(r, g, b, hlgPeak);
    }
    (void)channels;
}

float PixelLuma(float r, float g, float b, bool bt2020)
{
    if (bt2020)
        return kLuma2020R * r + kLuma2020G * g + kLuma2020B * b;
    return kLuma709R * r + kLuma709G * g + kLuma709B * b;
}

} // namespace

ToneMapOptions MakeDefaultToneMapOptions()
{
    ToneMapOptions options;
    options.structSize = static_cast<int>(sizeof(ToneMapOptions));
    options.enabled = 1;
    options.operatorType = TONEMAP_BT2390;
    options.targetNits = 100.0f;
    options.sourcePeakNits = 0.0f;
    options.exposure = 0.0f;
    return options;
}

int ValidateToneMapOptions(const ToneMapOptions& options, std::string* error)
{
    const int expected = static_cast<int>(sizeof(ToneMapOptions));
    if (options.structSize != 0 && options.structSize != expected)
    {
        if (error)
            *error = "structSize does not match ToneMapOptions";
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (options.enabled != 0 && options.enabled != 1)
    {
        if (error)
            *error = "enabled must be 0 or 1";
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (options.operatorType < TONEMAP_BT2390 ||
        options.operatorType > TONEMAP_NONE)
    {
        if (error)
            *error = "unknown operatorType";
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (!std::isfinite(options.targetNits) || options.targetNits < 1.0f ||
        options.targetNits > kMaxNits)
    {
        if (error)
            *error = "targetNits must be within [1, 10000]";
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (!std::isfinite(options.sourcePeakNits) || options.sourcePeakNits < 0.0f ||
        options.sourcePeakNits > kMaxNits)
    {
        if (error)
            *error = "sourcePeakNits must be 0 or within [1, 10000]";
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    if (!std::isfinite(options.exposure) || options.exposure < -20.0f ||
        options.exposure > 20.0f)
    {
        if (error)
            *error = "exposure must be within [-20, 20] stops";
        return IMAGE_ERROR_INVALID_FORMAT;
    }
    return IMAGE_ERROR_OK;
}

ToneMapOptions ResolveToneMapOptions()
{
    static const ToneMapOptions resolved = []() {
        ToneMapOptions options = MakeDefaultToneMapOptions();

        std::string value;

        if (LookupSetting(kEnvTonemap, kConfigTonemap, value))
            ParseOperator(value, options.operatorType);

        if (LookupSetting(kEnvTargetNits, kConfigTargetNits, value))
            ParseFloat(value, options.targetNits);

        if (LookupSetting(kEnvSourcePeakNits, kConfigSourcePeakNits, value))
            ParseFloat(value, options.sourcePeakNits);

        if (LookupSetting(kEnvExposure, kConfigExposure, value))
            ParseFloat(value, options.exposure);

        options.enabled = (options.operatorType != TONEMAP_NONE) ? 1 : 0;
        if (ValidateToneMapOptions(options, nullptr) != IMAGE_ERROR_OK)
            return MakeDefaultToneMapOptions();
        return options;
    }();
    return resolved;
}

float PqToNits(float pq)
{
    const float n = ClampF(pq, 0.0f, 1.0f);
    if (n <= 0.0f)
        return 0.0f;

    const float powered = std::pow(n, 1.0f / kPqM2);
    const float numerator = std::max(powered - kPqC1, 0.0f);
    const float denominator = kPqC2 - kPqC3 * powered;
    if (denominator <= 0.0f)
        return kMaxNits;

    return kMaxNits * std::pow(numerator / denominator, 1.0f / kPqM1);
}

float NitsToPq(float nits)
{
    const float x = ClampF(nits / kMaxNits, 0.0f, 1.0f);
    if (x <= 0.0f)
        return 0.0f;

    const float powered = std::pow(x, kPqM1);
    return std::pow((kPqC1 + kPqC2 * powered) / (1.0f + kPqC3 * powered), kPqM2);
}

float HlgToNits(float hlg, float peakNits)
{
    const float scene = HlgInverseOetf(hlg);
    if (scene <= 0.0f)
        return 0.0f;
    const float peak = (peakNits > 0.0f) ? peakNits : kHlgReferencePeak;
    return peak * std::pow(scene, kHlgGamma);
}

void Bt2020ToBt709(float& r, float& g, float& b)
{
    const float srcR = r;
    const float srcG = g;
    const float srcB = b;
    r =  1.6605f * srcR - 0.5876f * srcG - 0.0728f * srcB;
    g = -0.1246f * srcR + 1.1329f * srcG - 0.0083f * srcB;
    b = -0.0182f * srcR - 0.1006f * srcG + 1.1187f * srcB;
}

uint8_t LinearToSrgb8(float linear)
{
    return EncodeSrgb(linear, 0.0f);
}

int ToneMapHdr2Sdr(const uint16_t* src, int width, int height, int srcChannels,
                    int srcStride, int bitsPerChannel, bool bt2020Primaries,
                    TransferFunction transfer, const ToneMapOptions& options,
                    uint8_t* dst, int dstChannels)
{
    if (!src || !dst)
        return IMAGE_ERROR_NULL_POINTER;
    if (width <= 0 || height <= 0)
        return IMAGE_ERROR_INVALID_SIZE;
    if (srcChannels != 3 && srcChannels != 4)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (dstChannels != 3 && dstChannels != 4)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (srcStride != 0 && srcStride < width * srcChannels * 2)
        return IMAGE_ERROR_INVALID_SIZE;
    if (bitsPerChannel < 9 || bitsPerChannel > 16)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (transfer != TRANSFER_PQ && transfer != TRANSFER_HLG)
        return IMAGE_ERROR_UNSUPPORTED_CONVERSION;
    if (ValidateToneMapOptions(options, nullptr) != IMAGE_ERROR_OK)
        return IMAGE_ERROR_INVALID_FORMAT;

    const size_t rowSamples = (srcStride != 0)
        ? static_cast<size_t>(srcStride) / sizeof(uint16_t)
        : static_cast<size_t>(width) * srcChannels;

    const float maxSample = static_cast<float>((1 << bitsPerChannel) - 1);
    const float scale = 1.0f / maxSample;
    const float exposureGain = std::pow(2.0f, options.exposure);

    // The HLG OOTF needs a display peak up front; the BT.2100 reference
    // display (1000 nits) is assumed unless the caller supplies one.
    const float hlgPeak =
        (transfer == TRANSFER_HLG && options.sourcePeakNits > 0.0f)
            ? options.sourcePeakNits
            : kHlgReferencePeak;

    // Resolve the source peak.  HLG is display-referred by construction; when
    // no peak is supplied, assume the 1000-nit BT.2100 reference display.
    float peak = options.sourcePeakNits;
    if (peak <= 0.0f)
    {
        if (transfer == TRANSFER_HLG)
        {
            peak = kHlgReferencePeak;
        }
        else
        {
            float maxLuma = 0.0f;
            for (int y = 0; y < height; ++y)
            {
                const uint16_t* row = src + static_cast<size_t>(y) * rowSamples;
                for (int x = 0; x < width; ++x)
                {
                    const uint16_t* pixel = row + static_cast<size_t>(x) * srcChannels;
                    float r, g, b;
                    DecodeHdrSample(pixel, srcChannels, scale, transfer,
                                    hlgPeak, r, g, b);
                    const float luma = PixelLuma(r, g, b, bt2020Primaries);
                    if (luma > maxLuma)
                        maxLuma = luma;
                }
            }
            peak = maxLuma * exposureGain;
        }
    }
    else
    {
        peak *= exposureGain;
    }

    peak = ClampF(peak, options.targetNits, kMaxNits);
    const float outputScale = 1.0f / options.targetNits;

    for (int y = 0; y < height; ++y)
    {
        const uint16_t* srcRow = src + static_cast<size_t>(y) * rowSamples;
        uint8_t* dstRow = dst + static_cast<size_t>(y) * width * dstChannels;

        for (int x = 0; x < width; ++x)
        {
            const uint16_t* pixel = srcRow + static_cast<size_t>(x) * srcChannels;
            uint8_t* out = dstRow + static_cast<size_t>(x) * dstChannels;

            float r, g, b;
            DecodeHdrSample(pixel, srcChannels, scale, transfer,
                            hlgPeak, r, g, b);

            r *= exposureGain;
            g *= exposureGain;
            b *= exposureGain;

            const float luma = PixelLuma(r, g, b, bt2020Primaries);
            if (options.enabled)
            {
                const float mapped = ApplyOperator(luma, peak, options);
                const float factor = (luma > 0.0f) ? mapped / luma : 0.0f;
                r *= factor;
                g *= factor;
                b *= factor;
            }

            if (bt2020Primaries)
                Bt2020ToBt709(r, g, b);

            const float dither = DitherOffset(x, y);
            out[0] = EncodeSrgb(r * outputScale, dither);
            out[1] = EncodeSrgb(g * outputScale, dither);
            out[2] = EncodeSrgb(b * outputScale, dither);

            if (dstChannels == 4)
            {
                if (srcChannels == 4)
                {
                    const unsigned int alpha = static_cast<unsigned int>(pixel[3]);
                    const unsigned int maxVal = static_cast<unsigned int>(maxSample);
                    out[3] = static_cast<uint8_t>((alpha * 255u + maxVal / 2u) / maxVal);
                }
                else
                {
                    out[3] = 255;
                }
            }
        }
    }

    return IMAGE_ERROR_OK;
}

int ToneMapRadiance2Sdr(const float* src, int width, int height, int srcChannels,
                         const ToneMapOptions& options,
                         uint8_t* dst, int dstChannels)
{
    if (!src || !dst)
        return IMAGE_ERROR_NULL_POINTER;
    if (width <= 0 || height <= 0)
        return IMAGE_ERROR_INVALID_SIZE;
    if (srcChannels != 3 && srcChannels != 4)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (dstChannels != 3 && dstChannels != 4)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (ValidateToneMapOptions(options, nullptr) != IMAGE_ERROR_OK)
        return IMAGE_ERROR_INVALID_FORMAT;

    const float exposureGain = std::pow(2.0f, options.exposure);

    float peak = options.sourcePeakNits;
    if (peak <= 0.0f)
    {
        float maxLuma = 0.0f;
        for (int y = 0; y < height; ++y)
        {
            const float* row = src + static_cast<size_t>(y) * width * srcChannels;
            for (int x = 0; x < width; ++x)
            {
                const float* pixel = row + static_cast<size_t>(x) * srcChannels;
                const float r = std::max(pixel[0], 0.0f) * kRadianceWhiteNits;
                const float g = std::max(pixel[1], 0.0f) * kRadianceWhiteNits;
                const float b = std::max(pixel[2], 0.0f) * kRadianceWhiteNits;
                const float luma = PixelLuma(r, g, b, false);
                if (luma > maxLuma)
                    maxLuma = luma;
            }
        }
        peak = maxLuma * exposureGain;
    }
    else
    {
        peak *= exposureGain;
    }

    peak = ClampF(peak, options.targetNits, kMaxNits);
    const float outputScale = 1.0f / options.targetNits;

    for (int y = 0; y < height; ++y)
    {
        const float* srcRow = src + static_cast<size_t>(y) * width * srcChannels;
        uint8_t* dstRow = dst + static_cast<size_t>(y) * width * dstChannels;

        for (int x = 0; x < width; ++x)
        {
            const float* pixel = srcRow + static_cast<size_t>(x) * srcChannels;
            uint8_t* out = dstRow + static_cast<size_t>(x) * dstChannels;

            float r = std::max(pixel[0], 0.0f) * kRadianceWhiteNits * exposureGain;
            float g = std::max(pixel[1], 0.0f) * kRadianceWhiteNits * exposureGain;
            float b = std::max(pixel[2], 0.0f) * kRadianceWhiteNits * exposureGain;

            if (options.enabled)
            {
                const float luma = PixelLuma(r, g, b, false);
                const float mapped = ApplyOperator(luma, peak, options);
                const float factor = (luma > 0.0f) ? mapped / luma : 0.0f;
                r *= factor;
                g *= factor;
                b *= factor;
            }

            const float dither = DitherOffset(x, y);
            out[0] = EncodeSrgb(r * outputScale, dither);
            out[1] = EncodeSrgb(g * outputScale, dither);
            out[2] = EncodeSrgb(b * outputScale, dither);

            if (dstChannels == 4)
            {
                if (srcChannels == 4)
                    out[3] = EncodeSrgb(pixel[3], 0.0f);
                else
                    out[3] = 255;
            }
        }
    }

    return IMAGE_ERROR_OK;
}

Sdr2HdrOptions MakeDefaultSdr2HdrOptions()
{
    Sdr2HdrOptions options{};
    options.structSize = static_cast<int>(sizeof(Sdr2HdrOptions));
    options.enabled = 1;
    options.sdrWhiteNits = 100.0f;
    options.diffuseWhiteNits = 203.0f;
    options.peakNits = 1000.0f;
    options.highlightKnee = 0.9f;
    options.highlightGamma = 2.0f;
    return options;
}

int ValidateSdr2HdrOptions(const Sdr2HdrOptions& options, std::string* error)
{
    auto fail = [error](const char* message) {
        if (error != nullptr)
            *error = message;
        return IMAGE_ERROR_INVALID_FORMAT;
    };

    if (options.structSize != 0 &&
        options.structSize < static_cast<int>(sizeof(Sdr2HdrOptions)))
        return fail("invalid Sdr2HdrOptions structSize");

    if (!std::isfinite(options.sdrWhiteNits) ||
        !std::isfinite(options.diffuseWhiteNits) ||
        !std::isfinite(options.peakNits) ||
        !std::isfinite(options.highlightKnee) ||
        !std::isfinite(options.highlightGamma))
        return fail("non-finite SDR-to-HDR parameter");

    if (options.sdrWhiteNits <= 0.0f ||
        options.diffuseWhiteNits <= 0.0f ||
        options.peakNits <= 0.0f ||
        options.peakNits > kMaxNits ||
        options.diffuseWhiteNits > options.peakNits)
        return fail("invalid HDR luminance range");

    if (options.highlightKnee <= 0.0f || options.highlightKnee >= 1.0f)
        return fail("invalid HDR highlight knee");

    if (options.highlightGamma <= 0.0f)
        return fail("invalid HDR highlight gamma");

    return IMAGE_ERROR_OK;
}

int ConvertSdr2Hdr(const uint8_t* src, int width, int height, int srcChannels,
                   int srcStride, const Sdr2HdrOptions& options, uint8_t* dst)
{
    if (!src || !dst)
        return IMAGE_ERROR_NULL_POINTER;
    if (width <= 0 || height <= 0)
        return IMAGE_ERROR_INVALID_SIZE;
    if (srcChannels != 1 && srcChannels != 3 && srcChannels != 4)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (srcStride != 0 && srcStride < width * srcChannels)
        return IMAGE_ERROR_INVALID_SIZE;
    if (ValidateSdr2HdrOptions(options, nullptr) != IMAGE_ERROR_OK)
        return IMAGE_ERROR_INVALID_FORMAT;
    if (!options.enabled)
        return IMAGE_ERROR_INVALID_FORMAT;

    const size_t srcRowBytes = (srcStride != 0)
        ? static_cast<size_t>(srcStride)
        : static_cast<size_t>(width) * srcChannels;
    const float kneeSpan =
        std::max(1.0f - options.highlightKnee, 1.0e-6f);

    for (int y = 0; y < height; ++y)
    {
        const uint8_t* srcRow = src + static_cast<size_t>(y) * srcRowBytes;
        uint8_t* dstRow = dst + static_cast<size_t>(y) * width * 6;

        for (int x = 0; x < width; ++x)
        {
            const uint8_t* pixel =
                srcRow + static_cast<size_t>(x) * srcChannels;
            const uint8_t r8 = pixel[0];
            const uint8_t g8 = (srcChannels == 1) ? pixel[0] : pixel[1];
            const uint8_t b8 = (srcChannels == 1) ? pixel[0] : pixel[2];

            const float r = Srgb8ToLinear(r8);
            const float g = Srgb8ToLinear(g8);
            const float b = Srgb8ToLinear(b8);

            const float y709 = kLuma709R * r + kLuma709G * g + kLuma709B * b;
            const float lumaSdr =
                std::max(y709 * options.sdrWhiteNits, 1.0e-6f);
            float lumaHdr = y709 * options.diffuseWhiteNits;
            if (y709 > options.highlightKnee)
            {
                const float t = ClampF(
                    (y709 - options.highlightKnee) / kneeSpan, 0.0f, 1.0f);
                lumaHdr += (options.peakNits - options.diffuseWhiteNits) *
                    std::pow(t, options.highlightGamma);
            }

            const float gain = options.sdrWhiteNits * (lumaHdr / lumaSdr);
            const float n709[3] = { r * gain, g * gain, b * gain };
            const float n2020[3] = {
                k709To2020[0][0] * n709[0] + k709To2020[0][1] * n709[1] +
                    k709To2020[0][2] * n709[2],
                k709To2020[1][0] * n709[0] + k709To2020[1][1] * n709[1] +
                    k709To2020[1][2] * n709[2],
                k709To2020[2][0] * n709[0] + k709To2020[2][1] * n709[1] +
                    k709To2020[2][2] * n709[2]
            };

            const float dither =
                (kDither8x8[(y & 7) * 8 + (x & 7)] + 0.5f) / 64.0f - 0.5f;
            uint8_t* out = dstRow + static_cast<size_t>(x) * 6;
            for (int c = 0; c < 3; ++c)
            {
                const float pq = NitsToPq(std::max(n2020[c], 0.0f));
                int q = static_cast<int>(
                    std::floor(pq * 1023.0f + dither + 0.5f));
                q = std::min(std::max(q, 0), 1023);
                out[c * 2 + 0] = static_cast<uint8_t>(q & 0xFF);
                out[c * 2 + 1] = static_cast<uint8_t>((q >> 8) & 0xFF);
            }
        }
    }

    return IMAGE_ERROR_OK;
}

// ---- Raw HDR source decoding ----
namespace
    {
        thread_local std::string g_lastError;

        int Fail(int code, const char* message)
        {
            g_lastError = message != nullptr ? message : "";
            return code;
        }

        std::string LowerExtension(const char* filename)
        {
            std::string extension;
            if (filename == nullptr)
                return extension;

            const char* dot = std::strrchr(filename, '.');
            if (dot == nullptr)
                return extension;

            for (const char* p = dot + 1; *p != '\0'; ++p)
                extension.push_back(static_cast<char>(
                    std::tolower(static_cast<unsigned char>(*p))));
            return extension;
        }

        int ReadRadiance(const char* filename, Hdr2SdrSource& out)
        {
            int width = 0;
            int height = 0;
            int channels = 0;
            float* pixels = stbi_loadf(filename, &width, &height,
                &channels, 3);
            if (pixels == nullptr)
            {
                const char* reason = stbi_failure_reason();
                LOGE("ReadHdr2SdrSource: cannot decode %s: %s", filename,
                    reason != nullptr ? reason : "unknown error");
                return Fail(IMAGE_ERROR_FILE_READ_FAILED,
                    reason != nullptr ? reason : "Failed to decode HDR image");
            }

            if (width <= 0 || height <= 0)
            {
                stbi_image_free(pixels);
                return Fail(IMAGE_ERROR_INVALID_SIZE, "Invalid HDR image size");
            }

            const size_t count = static_cast<size_t>(width) *
                static_cast<size_t>(height) * 3;
            try
            {
                out.samplesFloat.assign(pixels, pixels + count);
            }
            catch (const std::bad_alloc&)
            {
                stbi_image_free(pixels);
                return Fail(IMAGE_ERROR_OUT_OF_MEMORY,
                    "Out of memory while decoding HDR image");
            }
            stbi_image_free(pixels);

            out.width = width;
            out.height = height;
            out.channels = 3;
            out.bitsPerChannel = 0;
            out.stride = width * 3 * static_cast<int>(sizeof(float));
            out.bt2020Primaries = false;
            out.transfer = TRANSFER_LINEAR;
            out.sourcePeakNits = 0.0f;
            out.samples16.clear();
            return IMAGE_ERROR_OK;
        }

#ifdef HAS_LIBHEIF
        int ReadHeif(const char* filename, Hdr2SdrSource& out)
        {
            struct heif_context* context = heif_context_alloc();
            if (context == nullptr)
                return Fail(IMAGE_ERROR_OUT_OF_MEMORY,
                    "Failed to allocate HEIF context");

            struct heif_error error = heif_context_read_from_file(context,
                filename, nullptr);
            if (error.code != heif_error_Ok)
            {
                LOGE("ReadHdr2SdrSource: cannot open %s: %s", filename,
                    error.message);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_FILE_OPEN_FAILED, error.message);
            }

            struct heif_image_handle* handle = nullptr;
            error = heif_context_get_primary_image_handle(context, &handle);
            if (error.code != heif_error_Ok || handle == nullptr)
            {
                LOGE("ReadHdr2SdrSource: no primary image in %s", filename);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_FILE_READ_FAILED,
                    "No primary image in HEIF file");
            }

            const int width = heif_image_handle_get_width(handle);
            const int height = heif_image_handle_get_height(handle);
            if (width <= 0 || height <= 0)
            {
                heif_image_handle_release(handle);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_INVALID_SIZE, "Invalid HEIF image size");
            }

            const int lumaBits =
                heif_image_handle_get_luma_bits_per_pixel(handle);
            int transferCode = 0;
            bool bt2020Primaries = false;
            heif_color_profile_nclx* nclx = nullptr;
            if (heif_image_handle_get_nclx_color_profile(handle, &nclx).code ==
                heif_error_Ok && nclx != nullptr)
            {
                transferCode = static_cast<int>(nclx->transfer_characteristics);
                bt2020Primaries = nclx->color_primaries ==
                    heif_color_primaries_ITU_R_BT_2020_2_and_2100_0;
                heif_nclx_color_profile_free(nclx);
            }

            const bool isPq = transferCode ==
                heif_transfer_characteristic_ITU_R_BT_2100_0_PQ;
            const bool isHlg = transferCode ==
                heif_transfer_characteristic_ITU_R_BT_2100_0_HLG;
            if (lumaBits <= 8 || (!isPq && !isHlg))
            {
                heif_image_handle_release(handle);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_FORMAT_NOT_SUPPORTED,
                    "HDR source is not PQ or HLG");
            }

            struct heif_image* image = nullptr;
            error = heif_decode_image(handle, &image, heif_colorspace_RGB,
                heif_chroma_interleaved_RRGGBBAA_LE, nullptr);
            if (error.code != heif_error_Ok || image == nullptr)
            {
                LOGE("ReadHdr2SdrSource: HDR decode failed for %s: %s", filename,
                    error.message);
                heif_image_handle_release(handle);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_FILE_READ_FAILED, error.message);
            }

            int stride = 0;
            const uint8_t* plane = heif_image_get_plane_readonly(image,
                heif_channel_interleaved, &stride);
            int bits = heif_image_get_bits_per_pixel_range(image,
                heif_channel_interleaved);
            if (bits < 9 || bits > 16)
                bits = lumaBits;
            if (bits < 9 || bits > 16)
                bits = 10;

            const size_t rowBytes = static_cast<size_t>(width) * 4 *
                sizeof(uint16_t);
            if (plane == nullptr || stride <= 0 ||
                static_cast<size_t>(stride) < rowBytes)
            {
                heif_image_release(image);
                heif_image_handle_release(handle);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_FILE_READ_FAILED,
                    "Invalid HDR image plane");
            }

            float sourcePeakNits = 0.0f;
            heif_content_light_level cll = {};
            heif_mastering_display_colour_volume mdcv = {};
            if (heif_image_handle_get_content_light_level(handle, &cll) &&
                cll.max_content_light_level > 0)
            {
                sourcePeakNits =
                    static_cast<float>(cll.max_content_light_level);
            }
            else if (heif_image_handle_get_mastering_display_colour_volume(
                         handle, &mdcv) &&
                     mdcv.max_display_mastering_luminance > 0)
            {
                sourcePeakNits = static_cast<float>(
                    mdcv.max_display_mastering_luminance) / 10000.0f;
            }

            try
            {
                out.samples16.resize(static_cast<size_t>(width) *
                    static_cast<size_t>(height) * 4);
            }
            catch (const std::bad_alloc&)
            {
                heif_image_release(image);
                heif_image_handle_release(handle);
                heif_context_free(context);
                return Fail(IMAGE_ERROR_OUT_OF_MEMORY,
                    "Out of memory while decoding HDR image");
            }

            const size_t rowSamples = static_cast<size_t>(width) * 4;
            for (int y = 0; y < height; ++y)
            {
                std::memcpy(out.samples16.data() + static_cast<size_t>(y) *
                        rowSamples,
                    plane + static_cast<size_t>(y) *
                        static_cast<size_t>(stride),
                    rowBytes);
            }

            heif_image_release(image);
            heif_image_handle_release(handle);
            heif_context_free(context);

            out.width = width;
            out.height = height;
            out.channels = 4;
            out.bitsPerChannel = bits;
            out.stride = static_cast<int>(rowBytes);
            out.bt2020Primaries = bt2020Primaries;
            out.transfer = isPq ? TRANSFER_PQ : TRANSFER_HLG;
            out.sourcePeakNits = sourcePeakNits;
            out.samplesFloat.clear();
            return IMAGE_ERROR_OK;
        }
#else
        int ReadHeif(const char*, Hdr2SdrSource&)
        {
            return Fail(IMAGE_ERROR_FORMAT_NOT_SUPPORTED,
                "HEIF/AVIF HDR support is not available");
        }
#endif
    } // namespace

    bool Hdr2SdrSource::Valid() const
    {
        if (width <= 0 || height <= 0 || channels < 3 || channels > 4)
            return false;

        const size_t pixels = static_cast<size_t>(width) *
            static_cast<size_t>(height);
        if (transfer == TRANSFER_LINEAR)
        {
            return !samplesFloat.empty() &&
                samplesFloat.size() >= pixels * static_cast<size_t>(channels);
        }
        return bitsPerChannel >= 9 && bitsPerChannel <= 16 &&
            !samples16.empty() &&
            samples16.size() >= pixels * static_cast<size_t>(channels);
    }

    int ReadHdr2SdrSource(const char* filename, Hdr2SdrSource& out)
    {
        out = Hdr2SdrSource();
        g_lastError.clear();

        if (filename == nullptr)
            return Fail(IMAGE_ERROR_NULL_POINTER, "Null filename");

        const std::string extension = LowerExtension(filename);
        if (extension == "hdr")
            return ReadRadiance(filename, out);
        if (extension == "heif" || extension == "heic" ||
            extension == "avif")
        {
            return ReadHeif(filename, out);
        }

        return Fail(IMAGE_ERROR_FORMAT_NOT_SUPPORTED,
            "Unsupported HDR source format");
    }

    int ReadHdr2SdrSource(const std::string& filename, Hdr2SdrSource& out)
    {
        return ReadHdr2SdrSource(filename.c_str(), out);
    }

    const char* LastHdr2SdrSourceError()
    {
        return g_lastError.c_str();
    }
} // namespace ImageHdr

int Hdr2SdrRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename)
    {
        LOGE("Hdr2SdrRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    // Radiance files carry RGBE, so ask stb for three channels.
    float* pixels = stbi_loadf(filename, &width, &height, &channels, 3);
    if (!pixels)
    {
        LOGE("Hdr2SdrRead: cannot decode %s: %s", filename,
            stbi_failure_reason());
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    if (width <= 0 || height <= 0)
    {
        stbi_image_free(pixels);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    Image::ImageBuffer buf = Image::ImageBuffer::Alloc(width, height, 3);
    if (!buf.Valid())
    {
        stbi_image_free(pixels);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    const ImageHdr::ToneMapOptions options = ImageHdr::ResolveToneMapOptions();
    const int result = ImageHdr::ToneMapRadiance2Sdr(
        pixels, width, height, 3, options, buf.data, 3);

    stbi_image_free(pixels);

    if (result != IMAGE_ERROR_OK)
    {
        LOGE("Hdr2SdrRead: tone mapping failed for %s (code %d)",
            filename, result);
        return result;
    }

    LOGI("load HDR image: %s with %d x %d", filename, width, height);
    out = std::move(buf);
    return IMAGE_ERROR_OK;
}