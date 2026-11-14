#include "test.h"
#include "gltonemap.h"
#include "imagehdrtonemap.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

using namespace ImageGL;

namespace
{

class ScopedToneMapConfig
{
public:
    ScopedToneMapConfig()
    {
        GlToneMapConfig previous{};
        previous.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
        if (GlToneMapGetConfig(&previous) == 0) {
            valid_ = true;
            config_ = previous;
        }
    }

    ~ScopedToneMapConfig()
    {
        if (valid_)
            GlToneMapConfigure(&config_);
        else
            GlToneMapResetConfig();
    }

    ScopedToneMapConfig(const ScopedToneMapConfig&) = delete;
    ScopedToneMapConfig& operator=(const ScopedToneMapConfig&) = delete;

private:
    bool valid_ = false;
    GlToneMapConfig config_{};
};

ImageHdr::ToneMapOptions CpuOptions(float targetNits, float sourcePeakNits,
                                    float exposure,
                                    ImageHdr::ToneMapOperator op)
{
    ImageHdr::ToneMapOptions options =
        ImageHdr::MakeDefaultToneMapOptions();
    options.structSize = static_cast<int>(sizeof(ImageHdr::ToneMapOptions));
    options.enabled = 1;
    options.operatorType = op;
    options.targetNits = targetNits;
    options.sourcePeakNits = sourcePeakNits;
    options.exposure = exposure;
    return options;
}

GlToneMapConfig GpuOptions(const ImageHdr::ToneMapOptions& options)
{
    GlToneMapConfig config{};
    config.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    config.enabled = options.enabled;
    config.op = static_cast<GlToneMapOperator>(options.operatorType);
    config.target_nits = options.targetNits;
    config.source_peak_nits = options.sourcePeakNits;
    config.exposure = options.exposure;
    return config;
}

uint16_t ToCode(float value, int bits)
{
    const int maxSample = (1 << bits) - 1;
    const float clamped = std::max(0.0f, std::min(1.0f, value));
    return static_cast<uint16_t>(clamped * static_cast<float>(maxSample) +
                                 0.5f);
}

uint16_t ToNitsSample(float nits, int bits)
{
    return ToCode(ImageHdr::NitsToPq(nits), bits);
}

void ExpectClose(const std::vector<unsigned char>& cpu,
                 const std::vector<unsigned char>& gpu, int tolerance)
{
    ASSERT_EQ(cpu.size(), gpu.size());
    int worst = 0;
    size_t worstIndex = 0;
    for (size_t i = 0; i < cpu.size(); ++i) {
        const int diff = std::abs(static_cast<int>(cpu[i]) -
                                  static_cast<int>(gpu[i]));
        if (diff > worst) {
            worst = diff;
            worstIndex = i;
        }
    }
    EXPECT_LE(worst, tolerance)
        << "worst byte " << worstIndex
        << ": cpu=" << static_cast<int>(cpu[worstIndex])
        << " gpu=" << static_cast<int>(gpu[worstIndex]);
}

class GlToneMapTest : public TestBase
{
};

} // namespace

TEST_F(GlToneMapTest, ConfigValidatesAndRoundTrips)
{
    ScopedToneMapConfig restore;
    GlToneMapResetConfig();

    GlToneMapConfig current{};
    current.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    ASSERT_EQ(GlToneMapGetConfig(&current), 0) << GlToneMapLastError();
    EXPECT_EQ(current.enabled, 1);
    EXPECT_EQ(current.op, GL_TONEMAP_BT2390);
    EXPECT_FLOAT_EQ(current.target_nits, 100.0f);
    EXPECT_FLOAT_EQ(current.source_peak_nits, 0.0f);
    EXPECT_FLOAT_EQ(current.exposure, 0.0f);

    GlToneMapConfig config = current;
    config.struct_size = 0; /* version-0 convenience */
    config.target_nits = 203.0f;
    config.source_peak_nits = 1000.0f;
    config.exposure = -1.0f;
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    current = GlToneMapConfig{};
    current.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    ASSERT_EQ(GlToneMapGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.target_nits, 203.0f);
    EXPECT_FLOAT_EQ(current.source_peak_nits, 1000.0f);
    EXPECT_FLOAT_EQ(current.exposure, -1.0f);

    const GlToneMapConfig valid = current;
    {
        GlToneMapConfig bad = valid;
        bad.struct_size = static_cast<int>(sizeof(GlToneMapConfig)) - 4;
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }
    {
        GlToneMapConfig bad = valid;
        bad.enabled = 2;
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }
    {
        GlToneMapConfig bad = valid;
        bad.op = static_cast<GlToneMapOperator>(42);
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }
    {
        GlToneMapConfig bad = valid;
        bad.target_nits = 0.0f;
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }
    {
        GlToneMapConfig bad = valid;
        bad.target_nits = 10001.0f;
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }
    {
        GlToneMapConfig bad = valid;
        bad.source_peak_nits = -1.0f;
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }
    {
        GlToneMapConfig bad = valid;
        bad.exposure = 21.0f;
        EXPECT_EQ(GlToneMapConfigure(&bad), -1);
    }

    EXPECT_EQ(GlToneMapConfigure(nullptr), -1);
    EXPECT_EQ(GlToneMapGetConfig(nullptr), -1);
    {
        GlToneMapConfig bad{};
        bad.struct_size = 4;
        EXPECT_EQ(GlToneMapGetConfig(&bad), -1);
    }

    current = GlToneMapConfig{};
    current.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    ASSERT_EQ(GlToneMapGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.target_nits, 203.0f);

    GlToneMapResetConfig();
    current = GlToneMapConfig{};
    current.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    ASSERT_EQ(GlToneMapGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.target_nits, 100.0f);
}

TEST_F(GlToneMapTest, OutputSizeIsPacked)
{
    EXPECT_EQ(GlToneMapOutputSize(0, 10, 3), 0u);
    EXPECT_EQ(GlToneMapOutputSize(-1, 10, 3), 0u);
    EXPECT_EQ(GlToneMapOutputSize(3, 4, 2), 0u);
    EXPECT_EQ(GlToneMapOutputSize(3, 4, 3), 36u);
    EXPECT_EQ(GlToneMapOutputSize(3, 4, 4), 48u);
}

TEST_F(GlToneMapTest, PqBt2020MatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const int width = 4;
    const int height = 3;
    const float nits[12][3] = {
        { 0.0f, 0.0f, 0.0f },
        { 100.0f, 100.0f, 100.0f },
        { 203.0f, 203.0f, 203.0f },
        { 1000.0f, 1000.0f, 1000.0f },
        { 4000.0f, 1000.0f, 100.0f },
        { 100.0f, 1000.0f, 4000.0f },
        { 50.0f, 50.0f, 4000.0f },
        { 1000.0f, 100.0f, 100.0f },
        { 0.1f, 0.1f, 0.1f },
        { 10000.0f, 10000.0f, 10000.0f },
        { 500.0f, 250.0f, 125.0f },
        { 125.0f, 250.0f, 500.0f },
    };
    const uint16_t alpha[12] = {
        0, 255, 512, 1023, 64, 900, 1, 1000, 300, 700, 128, 1023,
    };

    std::vector<uint16_t> src(static_cast<size_t>(width) * height * 4);
    for (size_t i = 0; i < 12; ++i) {
        src[i * 4 + 0] = ToNitsSample(nits[i][0], 10);
        src[i * 4 + 1] = ToNitsSample(nits[i][1], 10);
        src[i * 4 + 2] = ToNitsSample(nits[i][2], 10);
        src[i * 4 + 3] = alpha[i];
    }

    std::vector<unsigned char> cpu(static_cast<size_t>(width) * height * 4);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src.data(), width, height, 4, 0, 10, true,
                  ImageHdr::TRANSFER_PQ, options, cpu.data(), 4),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src.data(), width, height, 4, 0, 10, true,
                  GL_TONEMAP_TRANSFER_PQ, gpu.data(), 4),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, HlgMatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const int width = 5;
    const int height = 1;
    const float hlg[5][3] = {
        { 0.0f, 0.0f, 0.0f },
        { 0.25f, 0.25f, 0.25f },
        { 0.5f, 0.5f, 0.5f },
        { 0.75f, 0.75f, 0.75f },
        { 1.0f, 1.0f, 1.0f },
    };
    const uint16_t alpha[5] = { 0, 255, 512, 1023, 1023 };

    std::vector<uint16_t> src(static_cast<size_t>(width) * 4);
    for (size_t i = 0; i < 5; ++i) {
        src[i * 4 + 0] = ToCode(hlg[i][0], 10);
        src[i * 4 + 1] = ToCode(hlg[i][1], 10);
        src[i * 4 + 2] = ToCode(hlg[i][2], 10);
        src[i * 4 + 3] = alpha[i];
    }

    std::vector<unsigned char> cpu(static_cast<size_t>(width) * 4);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src.data(), width, height, 4, 0, 10, true,
                  ImageHdr::TRANSFER_HLG, options, cpu.data(), 4),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src.data(), width, height, 4, 0, 10, true,
                  GL_TONEMAP_TRANSFER_HLG, gpu.data(), 4),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, RadianceMatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const int width = 4;
    const int height = 2;
    const float src[8][4] = {
        { 0.0f, 0.0f, 0.0f, 1.0f },
        { 0.18f, 0.18f, 0.18f, 0.5f },
        { 1.0f, 1.0f, 1.0f, 1.0f },
        { 10.0f, 10.0f, 10.0f, 0.25f },
        { 4.0f, 0.5f, 0.1f, 1.0f },
        { -0.5f, 0.2f, 0.2f, 0.75f },
        { 0.01f, 0.01f, 0.01f, 0.0f },
        { 0.5f, 2.0f, 0.25f, 0.9f },
    };

    std::vector<float> pixels(static_cast<size_t>(width) * height * 4);
    for (size_t i = 0; i < 8; ++i) {
        for (int channel = 0; channel < 4; ++channel)
            pixels[i * 4 + static_cast<size_t>(channel)] =
                src[i][channel];
    }

    std::vector<unsigned char> cpu(
        static_cast<size_t>(width) * height * 4);
    ASSERT_EQ(ImageHdr::ToneMapRadianceToSdr(
                  pixels.data(), width, height, 4, options, cpu.data(), 4),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapRadianceToSdr(
                  pixels.data(), width, height, 4, gpu.data(), 4),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, AutoPeakMatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 0.0f, 0.5f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const uint16_t src[6] = {
        ToNitsSample(100.0f, 10),
        ToNitsSample(100.0f, 10),
        ToNitsSample(100.0f, 10),
        ToNitsSample(4000.0f, 10),
        ToNitsSample(4000.0f, 10),
        ToNitsSample(4000.0f, 10),
    };

    std::vector<unsigned char> cpu(6);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src, 2, 1, 3, 0, 10, false, ImageHdr::TRANSFER_PQ,
                  options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src, 2, 1, 3, 0, 10, false, GL_TONEMAP_TRANSFER_PQ,
                  gpu.data(), 3),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, OperatorsMatchCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const uint16_t src[9] = {
        ToNitsSample(100.0f, 10),
        ToNitsSample(100.0f, 10),
        ToNitsSample(100.0f, 10),
        ToNitsSample(500.0f, 10),
        ToNitsSample(500.0f, 10),
        ToNitsSample(500.0f, 10),
        ToNitsSample(2000.0f, 10),
        ToNitsSample(2000.0f, 10),
        ToNitsSample(2000.0f, 10),
    };

    const ImageHdr::ToneMapOperator operators[2] = {
        ImageHdr::TONEMAP_REINHARD,
        ImageHdr::TONEMAP_NONE,
    };

    for (int index = 0; index < 2; ++index) {
        const ImageHdr::ToneMapOptions options =
            CpuOptions(100.0f, 500.0f, 0.0f, operators[index]);
        const GlToneMapConfig config = GpuOptions(options);
        ASSERT_EQ(GlToneMapConfigure(&config), 0)
            << GlToneMapLastError();

        std::vector<unsigned char> cpu(9);
        ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                      src, 3, 1, 3, 0, 10, false, ImageHdr::TRANSFER_PQ,
                      options, cpu.data(), 3),
                  IMAGE_ERROR_OK);

        std::vector<unsigned char> gpu(cpu.size());
        ASSERT_EQ(GlToneMapHdrToSdr(
                      src, 3, 1, 3, 0, 10, false,
                      GL_TONEMAP_TRANSFER_PQ, gpu.data(), 3),
                  0) << GlToneMapLastError();

        ExpectClose(cpu, gpu, 2);
    }
}

TEST_F(GlToneMapTest, HlgAutoPeakMatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 0.0f, 1.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const uint16_t src[9] = {
        ToCode(0.25f, 10), ToCode(0.25f, 10), ToCode(0.25f, 10),
        ToCode(0.75f, 10), ToCode(0.75f, 10), ToCode(0.75f, 10),
        ToCode(1.0f, 10), ToCode(1.0f, 10), ToCode(1.0f, 10),
    };

    std::vector<unsigned char> cpu(9);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src, 3, 1, 3, 0, 10, true, ImageHdr::TRANSFER_HLG,
                  options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src, 3, 1, 3, 0, 10, true, GL_TONEMAP_TRANSFER_HLG,
                  gpu.data(), 3),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, RadianceAutoPeakMatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 0.0f, -0.5f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const float src[3][3] = {
        { 0.18f, 0.18f, 0.18f },
        { 5.0f, 5.0f, 5.0f },
        { 0.5f, 2.0f, 0.25f },
    };

    std::vector<unsigned char> cpu(9);
    ASSERT_EQ(ImageHdr::ToneMapRadianceToSdr(
                  &src[0][0], 3, 1, 3, options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapRadianceToSdr(
                  &src[0][0], 3, 1, 3, gpu.data(), 3),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, TwelveBitSamplesMatchCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const uint16_t src[6] = {
        ToNitsSample(100.0f, 12),
        ToNitsSample(250.0f, 12),
        ToNitsSample(500.0f, 12),
        ToNitsSample(1000.0f, 12),
        ToNitsSample(4000.0f, 12),
        ToNitsSample(10000.0f, 12),
    };

    std::vector<unsigned char> cpu(6);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src, 2, 1, 3, 0, 12, false, ImageHdr::TRANSFER_PQ,
                  options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src, 2, 1, 3, 0, 12, false, GL_TONEMAP_TRANSFER_PQ,
                  gpu.data(), 3),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, PreservesTopDownOrientation)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const int width = 2;
    const int height = 2;
    const float nits[4][3] = {
        { 1000.0f, 100.0f, 100.0f }, /* top-left: red */
        { 100.0f, 1000.0f, 100.0f }, /* top-right: green */
        { 100.0f, 100.0f, 1000.0f }, /* bottom-left: blue */
        { 1000.0f, 1000.0f, 1000.0f }, /* bottom-right: white */
    };

    std::vector<uint16_t> src(static_cast<size_t>(width) * height * 3);
    for (size_t i = 0; i < 4; ++i) {
        src[i * 3 + 0] = ToNitsSample(nits[i][0], 10);
        src[i * 3 + 1] = ToNitsSample(nits[i][1], 10);
        src[i * 3 + 2] = ToNitsSample(nits[i][2], 10);
    }

    std::vector<unsigned char> cpu(static_cast<size_t>(width) * height * 3);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src.data(), width, height, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src.data(), width, height, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, gpu.data(), 3),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
    EXPECT_GT(gpu[0], gpu[1]);
    EXPECT_GT(gpu[0], gpu[2]);
    EXPECT_GT(gpu[4], gpu[3]);
    EXPECT_GT(gpu[4], gpu[5]);
    EXPECT_GT(gpu[8], gpu[6]);
    EXPECT_GT(gpu[8], gpu[7]);
}

TEST_F(GlToneMapTest, StrideMatchesCpu)
{
    if (!GlToneMapIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlToneMapLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlToneMapConfig config = GpuOptions(options);
    ASSERT_EQ(GlToneMapConfigure(&config), 0) << GlToneMapLastError();

    const int width = 3;
    const int height = 2;
    const int srcChannels = 3;
    const int strideBytes =
        width * srcChannels * static_cast<int>(sizeof(uint16_t)) + 4;
    const int rowSamples = strideBytes / static_cast<int>(sizeof(uint16_t));
    std::vector<uint16_t> src(
        static_cast<size_t>(rowSamples) * height, 0xFFFFu);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float value = 100.0f + static_cast<float>(y * width + x) *
                                            300.0f;
            const size_t offset =
                static_cast<size_t>(y) * rowSamples +
                static_cast<size_t>(x) * srcChannels;
            src[offset + 0] = ToNitsSample(value, 10);
            src[offset + 1] = ToNitsSample(value * 0.5f, 10);
            src[offset + 2] = ToNitsSample(value * 0.25f, 10);
        }
    }

    std::vector<unsigned char> cpu(
        static_cast<size_t>(width) * height * srcChannels);
    ASSERT_EQ(ImageHdr::ToneMapHdrToSdr(
                  src.data(), width, height, srcChannels, strideBytes, 10,
                  false, ImageHdr::TRANSFER_PQ, options, cpu.data(),
                  srcChannels),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdrToSdr(
                  src.data(), width, height, srcChannels, strideBytes, 10,
                  false, GL_TONEMAP_TRANSFER_PQ, gpu.data(), srcChannels),
              0) << GlToneMapLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlToneMapTest, RejectsInvalidArguments)
{
    ScopedToneMapConfig restore;

    const uint16_t hdr[4] = { 0, 0, 0, 1023 };
    const float radiance[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    unsigned char dst[6] = {};

    EXPECT_EQ(GlToneMapHdrToSdr(
                  nullptr, 1, 1, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, nullptr, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 0, 1, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 2, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 2),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 3, 0, 8, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 3, 0, 17, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_LINEAR, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 2, 1, 3, 6, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);

    EXPECT_EQ(GlToneMapRadianceToSdr(
                  nullptr, 1, 1, 3, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapRadianceToSdr(
                  radiance, 1, 1, 3, nullptr, 3),
              -1);
    EXPECT_EQ(GlToneMapRadianceToSdr(
                  radiance, 1, 1, 2, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapRadianceToSdr(
                  radiance, 1, 1, 3, dst, 2),
              -1);

    GlToneMapConfig config = GpuOptions(
        CpuOptions(100.0f, 0.0f, 0.0f, ImageHdr::TONEMAP_BT2390));
    config.enabled = 0;
    ASSERT_EQ(GlToneMapConfigure(&config), 0);

    EXPECT_EQ(GlToneMapHdrToSdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_TONEMAP_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_NE(std::string(GlToneMapLastError()).find("disabled"),
              std::string::npos);
    EXPECT_EQ(GlToneMapRadianceToSdr(
                  radiance, 1, 1, 3, dst, 3),
              -1);
    EXPECT_NE(std::string(GlToneMapLastError()).find("disabled"),
              std::string::npos);

    GlToneMapResetConfig();
}
