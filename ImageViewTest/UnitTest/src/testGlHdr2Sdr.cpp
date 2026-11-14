#include "test.h"
#include "glhdr2sdr.h"
#include "imagehdr.h"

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
        GlHdr2SdrConfig previous{};
        previous.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig));
        if (GlHdr2SdrGetConfig(&previous) == 0) {
            valid_ = true;
            config_ = previous;
        }
    }

    ~ScopedToneMapConfig()
    {
        if (valid_)
            GlHdr2SdrConfigure(&config_);
        else
            GlHdr2SdrResetConfig();
    }

    ScopedToneMapConfig(const ScopedToneMapConfig&) = delete;
    ScopedToneMapConfig& operator=(const ScopedToneMapConfig&) = delete;

private:
    bool valid_ = false;
    GlHdr2SdrConfig config_{};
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

GlHdr2SdrConfig GpuOptions(const ImageHdr::ToneMapOptions& options)
{
    GlHdr2SdrConfig config{};
    config.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig));
    config.enabled = options.enabled;
    config.op = static_cast<GlHdr2SdrOperator>(options.operatorType);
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

class GlHdr2SdrTest : public TestBase
{
};

} // namespace

TEST_F(GlHdr2SdrTest, ConfigValidatesAndRoundTrips)
{
    ScopedToneMapConfig restore;
    GlHdr2SdrResetConfig();

    GlHdr2SdrConfig current{};
    current.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig));
    ASSERT_EQ(GlHdr2SdrGetConfig(&current), 0) << GlHdr2SdrLastError();
    EXPECT_EQ(current.enabled, 1);
    EXPECT_EQ(current.op, GL_HDR2SDR_BT2390);
    EXPECT_FLOAT_EQ(current.target_nits, 100.0f);
    EXPECT_FLOAT_EQ(current.source_peak_nits, 0.0f);
    EXPECT_FLOAT_EQ(current.exposure, 0.0f);

    GlHdr2SdrConfig config = current;
    config.struct_size = 0; /* version-0 convenience */
    config.target_nits = 203.0f;
    config.source_peak_nits = 1000.0f;
    config.exposure = -1.0f;
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

    current = GlHdr2SdrConfig{};
    current.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig));
    ASSERT_EQ(GlHdr2SdrGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.target_nits, 203.0f);
    EXPECT_FLOAT_EQ(current.source_peak_nits, 1000.0f);
    EXPECT_FLOAT_EQ(current.exposure, -1.0f);

    const GlHdr2SdrConfig valid = current;
    {
        GlHdr2SdrConfig bad = valid;
        bad.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig)) - 4;
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }
    {
        GlHdr2SdrConfig bad = valid;
        bad.enabled = 2;
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }
    {
        GlHdr2SdrConfig bad = valid;
        bad.op = static_cast<GlHdr2SdrOperator>(42);
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }
    {
        GlHdr2SdrConfig bad = valid;
        bad.target_nits = 0.0f;
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }
    {
        GlHdr2SdrConfig bad = valid;
        bad.target_nits = 10001.0f;
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }
    {
        GlHdr2SdrConfig bad = valid;
        bad.source_peak_nits = -1.0f;
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }
    {
        GlHdr2SdrConfig bad = valid;
        bad.exposure = 21.0f;
        EXPECT_EQ(GlHdr2SdrConfigure(&bad), -1);
    }

    EXPECT_EQ(GlHdr2SdrConfigure(nullptr), -1);
    EXPECT_EQ(GlHdr2SdrGetConfig(nullptr), -1);
    {
        GlHdr2SdrConfig bad{};
        bad.struct_size = 4;
        EXPECT_EQ(GlHdr2SdrGetConfig(&bad), -1);
    }

    current = GlHdr2SdrConfig{};
    current.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig));
    ASSERT_EQ(GlHdr2SdrGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.target_nits, 203.0f);

    GlHdr2SdrResetConfig();
    current = GlHdr2SdrConfig{};
    current.struct_size = static_cast<int>(sizeof(GlHdr2SdrConfig));
    ASSERT_EQ(GlHdr2SdrGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.target_nits, 100.0f);
}

TEST_F(GlHdr2SdrTest, OutputSizeIsPacked)
{
    EXPECT_EQ(GlHdr2SdrOutputSize(0, 10, 3), 0u);
    EXPECT_EQ(GlHdr2SdrOutputSize(-1, 10, 3), 0u);
    EXPECT_EQ(GlHdr2SdrOutputSize(3, 4, 2), 0u);
    EXPECT_EQ(GlHdr2SdrOutputSize(3, 4, 3), 36u);
    EXPECT_EQ(GlHdr2SdrOutputSize(3, 4, 4), 48u);
}

TEST_F(GlHdr2SdrTest, PqBt2020MatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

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
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src.data(), width, height, 4, 0, 10, true,
                  ImageHdr::TRANSFER_PQ, options, cpu.data(), 4),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src.data(), width, height, 4, 0, 10, true,
                  GL_HDR2SDR_TRANSFER_PQ, gpu.data(), 4),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, HlgMatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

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
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src.data(), width, height, 4, 0, 10, true,
                  ImageHdr::TRANSFER_HLG, options, cpu.data(), 4),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src.data(), width, height, 4, 0, 10, true,
                  GL_HDR2SDR_TRANSFER_HLG, gpu.data(), 4),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, RadianceMatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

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
    ASSERT_EQ(ImageHdr::ToneMapRadiance2Sdr(
                  pixels.data(), width, height, 4, options, cpu.data(), 4),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapRadiance2Sdr(
                  pixels.data(), width, height, 4, gpu.data(), 4),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, AutoPeakMatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 0.0f, 0.5f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

    const uint16_t src[6] = {
        ToNitsSample(100.0f, 10),
        ToNitsSample(100.0f, 10),
        ToNitsSample(100.0f, 10),
        ToNitsSample(4000.0f, 10),
        ToNitsSample(4000.0f, 10),
        ToNitsSample(4000.0f, 10),
    };

    std::vector<unsigned char> cpu(6);
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 10, false, ImageHdr::TRANSFER_PQ,
                  options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 10, false, GL_HDR2SDR_TRANSFER_PQ,
                  gpu.data(), 3),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, OperatorsMatchCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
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
        const GlHdr2SdrConfig config = GpuOptions(options);
        ASSERT_EQ(GlHdr2SdrConfigure(&config), 0)
            << GlHdr2SdrLastError();

        std::vector<unsigned char> cpu(9);
        ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                      src, 3, 1, 3, 0, 10, false, ImageHdr::TRANSFER_PQ,
                      options, cpu.data(), 3),
                  IMAGE_ERROR_OK);

        std::vector<unsigned char> gpu(cpu.size());
        ASSERT_EQ(GlToneMapHdr2Sdr(
                      src, 3, 1, 3, 0, 10, false,
                      GL_HDR2SDR_TRANSFER_PQ, gpu.data(), 3),
                  0) << GlHdr2SdrLastError();

        ExpectClose(cpu, gpu, 2);
    }
}

TEST_F(GlHdr2SdrTest, HlgAutoPeakMatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 0.0f, 1.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

    const uint16_t src[9] = {
        ToCode(0.25f, 10), ToCode(0.25f, 10), ToCode(0.25f, 10),
        ToCode(0.75f, 10), ToCode(0.75f, 10), ToCode(0.75f, 10),
        ToCode(1.0f, 10), ToCode(1.0f, 10), ToCode(1.0f, 10),
    };

    std::vector<unsigned char> cpu(9);
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 3, 1, 3, 0, 10, true, ImageHdr::TRANSFER_HLG,
                  options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src, 3, 1, 3, 0, 10, true, GL_HDR2SDR_TRANSFER_HLG,
                  gpu.data(), 3),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, RadianceAutoPeakMatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 0.0f, -0.5f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

    const float src[3][3] = {
        { 0.18f, 0.18f, 0.18f },
        { 5.0f, 5.0f, 5.0f },
        { 0.5f, 2.0f, 0.25f },
    };

    std::vector<unsigned char> cpu(9);
    ASSERT_EQ(ImageHdr::ToneMapRadiance2Sdr(
                  &src[0][0], 3, 1, 3, options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapRadiance2Sdr(
                  &src[0][0], 3, 1, 3, gpu.data(), 3),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, TwelveBitSamplesMatchCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

    const uint16_t src[6] = {
        ToNitsSample(100.0f, 12),
        ToNitsSample(250.0f, 12),
        ToNitsSample(500.0f, 12),
        ToNitsSample(1000.0f, 12),
        ToNitsSample(4000.0f, 12),
        ToNitsSample(10000.0f, 12),
    };

    std::vector<unsigned char> cpu(6);
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 12, false, ImageHdr::TRANSFER_PQ,
                  options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 12, false, GL_HDR2SDR_TRANSFER_PQ,
                  gpu.data(), 3),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, PreservesTopDownOrientation)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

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
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src.data(), width, height, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, cpu.data(), 3),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src.data(), width, height, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, gpu.data(), 3),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
    EXPECT_GT(gpu[0], gpu[1]);
    EXPECT_GT(gpu[0], gpu[2]);
    EXPECT_GT(gpu[4], gpu[3]);
    EXPECT_GT(gpu[4], gpu[5]);
    EXPECT_GT(gpu[8], gpu[6]);
    EXPECT_GT(gpu[8], gpu[7]);
}

TEST_F(GlHdr2SdrTest, StrideMatchesCpu)
{
    if (!GlHdr2SdrIsAvailable()) {
        SkipTest(std::string("tone map GL unavailable: ") +
                 GlHdr2SdrLastError());
        return;
    }

    ScopedToneMapConfig restore;
    const ImageHdr::ToneMapOptions options =
        CpuOptions(100.0f, 1000.0f, 0.0f, ImageHdr::TONEMAP_BT2390);
    const GlHdr2SdrConfig config = GpuOptions(options);
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0) << GlHdr2SdrLastError();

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
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src.data(), width, height, srcChannels, strideBytes, 10,
                  false, ImageHdr::TRANSFER_PQ, options, cpu.data(),
                  srcChannels),
              IMAGE_ERROR_OK);

    std::vector<unsigned char> gpu(cpu.size());
    ASSERT_EQ(GlToneMapHdr2Sdr(
                  src.data(), width, height, srcChannels, strideBytes, 10,
                  false, GL_HDR2SDR_TRANSFER_PQ, gpu.data(), srcChannels),
              0) << GlHdr2SdrLastError();

    ExpectClose(cpu, gpu, 2);
}

TEST_F(GlHdr2SdrTest, RejectsInvalidArguments)
{
    ScopedToneMapConfig restore;

    const uint16_t hdr[4] = { 0, 0, 0, 1023 };
    const float radiance[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    unsigned char dst[6] = {};

    EXPECT_EQ(GlToneMapHdr2Sdr(
                  nullptr, 1, 1, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, nullptr, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 0, 1, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 2, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 2),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 3, 0, 8, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 3, 0, 17, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_LINEAR, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 2, 1, 3, 6, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);

    EXPECT_EQ(GlToneMapRadiance2Sdr(
                  nullptr, 1, 1, 3, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapRadiance2Sdr(
                  radiance, 1, 1, 3, nullptr, 3),
              -1);
    EXPECT_EQ(GlToneMapRadiance2Sdr(
                  radiance, 1, 1, 2, dst, 3),
              -1);
    EXPECT_EQ(GlToneMapRadiance2Sdr(
                  radiance, 1, 1, 3, dst, 2),
              -1);

    GlHdr2SdrConfig config = GpuOptions(
        CpuOptions(100.0f, 0.0f, 0.0f, ImageHdr::TONEMAP_BT2390));
    config.enabled = 0;
    ASSERT_EQ(GlHdr2SdrConfigure(&config), 0);

    EXPECT_EQ(GlToneMapHdr2Sdr(
                  hdr, 1, 1, 3, 0, 10, false,
                  GL_HDR2SDR_TRANSFER_PQ, dst, 3),
              -1);
    EXPECT_NE(std::string(GlHdr2SdrLastError()).find("disabled"),
              std::string::npos);
    EXPECT_EQ(GlToneMapRadiance2Sdr(
                  radiance, 1, 1, 3, dst, 3),
              -1);
    EXPECT_NE(std::string(GlHdr2SdrLastError()).find("disabled"),
              std::string::npos);

    GlHdr2SdrResetConfig();
}
