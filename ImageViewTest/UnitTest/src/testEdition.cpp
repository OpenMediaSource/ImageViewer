#include "test.h"

#include "edition.h"
#include "edition_internal.h"
#include "glbackend.h"
#include "glheadless.h"
#include "glscale.h"
#include "glformattrans.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

namespace
{

std::string MakePayload(Edition::Level level,
                        const std::string& expires,
                        const std::string& machine)
{
    Edition::Info info;
    info.level = level;
    info.licensee = "UnitTest";
    info.issued = "2026-01-01";
    info.expires = expires;
    info.machine = machine;
    return Edition::Internal::BuildPayload(info);
}

class ScopedGpuEnabled
{
public:
    explicit ScopedGpuEnabled(bool enabled) : previous_(ImageGL::GlGpuEnabled())
    {
        ImageGL::SetGpuEnabled(enabled);
    }
    ~ScopedGpuEnabled() { ImageGL::SetGpuEnabled(previous_); }

    ScopedGpuEnabled(const ScopedGpuEnabled&) = delete;
    ScopedGpuEnabled& operator=(const ScopedGpuEnabled&) = delete;

private:
    bool previous_;
};

} // namespace

TEST(EditionTest, ProLicenseVerifies)
{
    const std::string payload = MakePayload(Edition::Level::Pro, "2999-12-31", "");
    const std::string code = Edition::Internal::SignCode(payload);

    Edition::Info info;
    std::string error;
    ASSERT_TRUE(Edition::Internal::VerifyCode(code, info, error)) << error;
    EXPECT_EQ(Edition::Level::Pro, info.level);
    EXPECT_EQ("UnitTest", info.licensee);
}

TEST(EditionTest, BasicPayloadIsRejected)
{
    const std::string payload = MakePayload(Edition::Level::Basic, "", "");
    const std::string code = Edition::Internal::SignCode(payload);

    Edition::Info info;
    std::string error;
    EXPECT_FALSE(Edition::Internal::VerifyCode(code, info, error));
    EXPECT_FALSE(error.empty());
}

TEST(EditionTest, TamperedSignatureIsRejected)
{
    const std::string payload = MakePayload(Edition::Level::Pro, "", "");
    std::string code = Edition::Internal::SignCode(payload);
    ASSERT_FALSE(code.empty());
    code.back() = (code.back() == 'A') ? 'B' : 'A';

    Edition::Info info;
    std::string error;
    EXPECT_FALSE(Edition::Internal::VerifyCode(code, info, error));
}

TEST(EditionTest, ExpiredLicenseIsRejected)
{
    const std::string payload = MakePayload(Edition::Level::Pro, "2000-01-01", "");
    const std::string code = Edition::Internal::SignCode(payload);

    Edition::Info info;
    std::string error;
    EXPECT_FALSE(Edition::Internal::VerifyCode(code, info, error));
    EXPECT_NE(std::string::npos, error.find("expired"));
}

TEST(EditionTest, MachineBindingMismatchIsRejected)
{
    const std::string payload = MakePayload(Edition::Level::Pro, "", "0000000000000000");
    const std::string code = Edition::Internal::SignCode(payload);

    Edition::Info info;
    std::string error;
    EXPECT_FALSE(Edition::Internal::VerifyCode(code, info, error));
    // Either the machine hash differs, or the machine id is unavailable.
    EXPECT_FALSE(error.empty());
}

TEST(EditionTest, GarbageCodeIsRejected)
{
    Edition::Info info;
    std::string error;
    EXPECT_FALSE(Edition::Internal::VerifyCode("not-a-license", info, error));
    EXPECT_FALSE(Edition::Internal::VerifyCode("IV1.!!!.!!!", info, error));
}

TEST(EditionTest, ActivationRoundTrip)
{
    const std::string path = "iv_test_license.lic";
    std::remove(path.c_str());

#ifdef _WIN32
    _putenv_s("IV_LICENSE_PATH", path.c_str());
#else
    setenv("IV_LICENSE_PATH", path.c_str(), 1);
#endif

    const std::string code =
        Edition::Internal::SignCode(MakePayload(Edition::Level::Pro, "2999-12-31", ""));
    ASSERT_TRUE(Edition::Activate(code));
    EXPECT_TRUE(Edition::IsPro());
    EXPECT_TRUE(Edition::HasFeature(Edition::Feature::Batch));
    EXPECT_TRUE(Edition::HasFeature(Edition::Feature::Gpu));
    EXPECT_TRUE(Edition::HasFeature(Edition::Feature::ImageAccelerate));

    // Simulate a fresh process: reload from the persisted file.
    ASSERT_TRUE(Edition::Initialize());
    EXPECT_TRUE(Edition::IsPro());
    EXPECT_EQ(Edition::Level::Pro, Edition::GetLevel());

#ifdef _WIN32
    _putenv_s("IV_LICENSE_PATH", "");
#else
    unsetenv("IV_LICENSE_PATH");
#endif
    std::remove(path.c_str());
    Edition::Initialize();
}

TEST(EditionTest, BasicEditionHasCpuBatchOnly)
{
    const std::string path = "iv_test_basic_license.lic";
    std::remove(path.c_str());

    const char* previous = std::getenv("IV_LICENSE_PATH");
    const std::string previousPath = previous ? previous : "";
    const bool hadPrevious = (previous != nullptr);

#ifdef _WIN32
    _putenv_s("IV_LICENSE_PATH", path.c_str());
#else
    setenv("IV_LICENSE_PATH", path.c_str(), 1);
#endif

    EXPECT_FALSE(Edition::Initialize());
    EXPECT_FALSE(Edition::IsPro());
    EXPECT_TRUE(Edition::HasFeature(Edition::Feature::Batch));
    EXPECT_FALSE(Edition::HasFeature(Edition::Feature::Gpu));
    EXPECT_FALSE(Edition::HasFeature(Edition::Feature::ImageAccelerate));

#ifdef _WIN32
    _putenv_s("IV_LICENSE_PATH", hadPrevious ? previousPath.c_str() : "");
#else
    if (hadPrevious)
        setenv("IV_LICENSE_PATH", previousPath.c_str(), 1);
    else
        unsetenv("IV_LICENSE_PATH");
#endif

    std::remove(path.c_str());
    Edition::Initialize();
}

TEST(GpuPolicyTest, DisabledRejectsGpuEntryPoints)
{
    ScopedGpuEnabled gpu(false);

    EXPECT_FALSE(ImageGL::GlGpuEnabled());
    EXPECT_NE(0, ImageGL::GlInitHeadless());
    EXPECT_FALSE(ImageGL::GlScaleIsAvailable());
    EXPECT_FALSE(ImageGL::GlFormatConvertSupported(0, 0));

    unsigned char src[16 * 16 * 4] = {};
    unsigned char dst[32 * 32 * 4] = {};
    EXPECT_NE(0, ImageGL::GlScale(src, 16, 16, dst, 32, 32));
}

TEST(GpuPolicyTest, EnabledRestoresGpuFlag)
{
    ScopedGpuEnabled gpu(true);
    EXPECT_TRUE(ImageGL::GlGpuEnabled());
}
