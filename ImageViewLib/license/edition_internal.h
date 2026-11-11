#ifndef IMAGEVIEW_LICENSE_EDITION_INTERNAL_H
#define IMAGEVIEW_LICENSE_EDITION_INTERNAL_H

#include "edition.h"

#include <string>

// Helpers used by the offline license signing tool and by unit tests. Not part
// of the public library surface.
namespace Edition
{
namespace Internal
{

// Serialize license fields into the canonical payload string.
std::string BuildPayload(const Info& info);

// Sign a payload and return an "IV1.<payload>.<signature>" activation code.
std::string SignCode(const std::string& payload);

// Verify a raw code without touching disk or global state.
bool VerifyCode(const std::string& code, Info& out, std::string& error);

} // namespace Internal
} // namespace Edition

#endif // IMAGEVIEW_LICENSE_EDITION_INTERNAL_H
