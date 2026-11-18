#ifndef IMAGEVIEW_LICENSE_EDITION_H
#define IMAGEVIEW_LICENSE_EDITION_H

#include <string>

// Basic / Pro edition control backed by an offline license file or activation
// code. Verification is signature-based (HMAC-SHA256 with an embedded key), so
// activating a Pro license never requires a network connection.
namespace Edition
{

enum class Level
{
    Basic = 0,
    Pro = 1
};

enum class Feature
{
    Gpu = 0,
    // Batch processing is available in both editions; the Basic edition runs
    // it on the CPU only because GPU acceleration is a Pro feature.
    Batch = 1,
    ImageAccelerate = 2
};

struct Info
{
    Level level = Level::Basic;
    std::string licensee;
    std::string issued;
    std::string expires;   // empty = perpetual
    std::string machine;   // empty = not bound to a device
    std::string error;     // reason the license was rejected (Basic fallback)
};

// Load and validate the license file (if any). Safe to call repeatedly; an
// invalid or missing license leaves the app in Basic mode. Never throws.
bool Initialize();

// Validate @p code and, on success, persist it to the license file and switch
// to the decoded edition immediately.
bool Activate(const std::string& code);

// Validate and activate a license file at an explicit path.
bool ActivateFromFile(const std::string& path);

// Current license state (always valid after Initialize(); Basic by default).
const Info& Get();
Level GetLevel();

// Convenience shortcuts.
bool IsPro();
bool HasFeature(Feature feature);

// Stable hashed machine identifier used for optional device binding.
std::string CurrentMachineId();

// Absolute (or CWD-relative) path of the license file.
std::string LicensePath();

} // namespace Edition

#endif // IMAGEVIEW_LICENSE_EDITION_H
