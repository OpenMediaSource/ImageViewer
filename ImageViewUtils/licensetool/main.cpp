// Offline license signing tool (vendor-side only; not shipped in the app
// package). Generates an activation code accepted by the app and CLI tools.
//
// Usage:
//   ImageViewLicenseTool <licensee> [expires=YYYY-MM-DD] [machine=<id>]
//
// Examples:
//   ImageViewLicenseTool "ACME Corp"
//   ImageViewLicenseTool "ACME Corp" expires=2027-12-31
//   ImageViewLicenseTool "ACME Corp" machine=0123456789abcdef
//
// A machine-bound license only activates on the machine whose "Machine ID"
// (shown in Help > License / Activate Pro) matches.

#include "edition.h"
#include "edition_internal.h"

#include <iostream>
#include <string>

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr
            << "Usage: " << argv[0]
            << " <licensee> [expires=YYYY-MM-DD] [machine=<machine-id>]\n";
        return 1;
    }

    Edition::Info info;
    info.level = Edition::Level::Pro;
    info.licensee = argv[1];
    info.issued = "2026-01-01";

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        const size_t eq = arg.find('=');
        if (eq == std::string::npos) {
            std::cerr << "Ignoring unrecognized argument: " << arg << "\n";
            continue;
        }
        const std::string key = arg.substr(0, eq);
        const std::string value = arg.substr(eq + 1);
        if (key == "expires") {
            info.expires = value;
        } else if (key == "machine") {
            info.machine = value;
        } else if (key == "issued") {
            info.issued = value;
        } else {
            std::cerr << "Ignoring unknown key: " << key << "\n";
        }
    }

    const std::string payload = Edition::Internal::BuildPayload(info);
    const std::string code = Edition::Internal::SignCode(payload);

    // Self-check the signature before printing so a bad key/config never ships
    // silently. Do not use VerifyCode here: it also checks expiry and the
    // current machine, which would reject vendor-side codes issued for another
    // machine or for a future/expired test date.
    std::string error;
    if (!Edition::Internal::VerifySignature(code, error)) {
        std::cerr << "Internal error, generated code is invalid: " << error << "\n";
        return 1;
    }

    std::cout << code << "\n";
    return 0;
}
