#include "edition.h"
#include "edition_internal.h"
#include "sha256.h"
#include "machine_id.h"

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <mutex>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace Edition
{

namespace
{

// Embedded verification key. In a symmetric scheme this is also the signing
// key; it is kept out of the public API and only the offline signing tool and
// unit tests include edition_internal.h.
const char* const kLicenseKey =
    "ImageViewer-Pro-2026-7f3c9a1e5b8d2046cafebabe0123456789abcdef";

std::mutex g_mutex;
Info g_info;
bool g_initialized = false;

std::string Sanitize(std::string value)
{
    for (char& c : value) {
        if (c == ';' || c == '\n' || c == '\r' || c == '=') {
            c = '_';
        }
    }
    return value;
}

std::string Trim(const std::string& value)
{
    size_t start = 0;
    while (start < value.size() &&
           (value[start] == ' ' || value[start] == '\t' ||
            value[start] == '\r' || value[start] == '\n')) {
        ++start;
    }
    size_t end = value.size();
    while (end > start &&
           (value[end - 1] == ' ' || value[end - 1] == '\t' ||
            value[end - 1] == '\r' || value[end - 1] == '\n')) {
        --end;
    }
    return value.substr(start, end - start);
}

std::string Today()
{
    const std::time_t now = std::time(nullptr);
    std::tm tmValue{};
#ifdef _WIN32
    localtime_s(&tmValue, &now);
#else
    localtime_r(&now, &tmValue);
#endif
    char buffer[11] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &tmValue);
    return buffer;
}

std::string ExecutableDir()
{
#ifdef _WIN32
    char buffer[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }
    std::string path(buffer, length);
#else
    char buffer[4096] = {};
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0) {
        return {};
    }
    std::string path(buffer, static_cast<size_t>(length));
#endif
    const size_t slash = path.find_last_of("/\\");
    if (slash == std::string::npos) {
        return {};
    }
    return path.substr(0, slash);
}

bool ParsePayload(const std::string& payload, Info& out, std::string& error,
                  bool checkRuntime)
{
    out = Info{};
    out.level = Level::Basic;

    std::string editionValue;
    bool haveEdition = false;

    size_t start = 0;
    while (start <= payload.size()) {
        const size_t sep = payload.find(';', start);
        const std::string token = payload.substr(
            start, sep == std::string::npos ? std::string::npos : sep - start);
        start = (sep == std::string::npos) ? payload.size() + 1 : sep + 1;

        if (token.empty()) {
            continue;
        }
        const size_t eq = token.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = token.substr(0, eq);
        const std::string value = token.substr(eq + 1);

        if (key == "edition") {
            editionValue = value;
            haveEdition = true;
        } else if (key == "licensee") {
            out.licensee = value;
        } else if (key == "issued") {
            out.issued = value;
        } else if (key == "expires") {
            out.expires = value;
        } else if (key == "machine") {
            out.machine = value;
        }
    }

    if (!haveEdition || editionValue != "pro") {
        error = "license is not a Pro edition";
        return false;
    }
    out.level = Level::Pro;

    if (checkRuntime) {
        if (!out.expires.empty() && out.expires < Today()) {
            error = "license expired on " + out.expires;
            return false;
        }

        if (!out.machine.empty()) {
            const std::string current = CurrentMachineId();
            if (current.empty() || current != out.machine) {
                error = "license is bound to a different machine";
                return false;
            }
        }
    }

    return true;
}

bool DecodeAndVerify(const std::string& code, std::string& payload,
                     std::string& error)
{
    const std::string trimmed = Trim(code);
    if (trimmed.empty()) {
        error = "license is empty";
        return false;
    }

    const size_t firstDot = trimmed.find('.');
    if (firstDot == std::string::npos || trimmed.substr(0, firstDot) != "IV1") {
        error = "unsupported license format";
        return false;
    }
    const size_t secondDot = trimmed.find('.', firstDot + 1);
    if (secondDot == std::string::npos ||
        trimmed.find('.', secondDot + 1) != std::string::npos) {
        error = "malformed license code";
        return false;
    }

    const std::string payloadText = trimmed.substr(firstDot + 1, secondDot - firstDot - 1);
    const std::string signatureText = trimmed.substr(secondDot + 1);

    std::string signature;
    if (!EditionCrypto::Base64UrlDecode(payloadText, payload) ||
        !EditionCrypto::Base64UrlDecode(signatureText, signature)) {
        error = "license payload is not valid base64";
        return false;
    }

    const std::string expected = EditionCrypto::HmacSha256(kLicenseKey, payload);
    if (!EditionCrypto::ConstantTimeEquals(expected, signature)) {
        error = "license signature is invalid";
        return false;
    }

    return true;
}

std::string FeaturesField(Level level)
{
    return level == Level::Pro ? "gpu,batch,accelerate" : "none";
}

} // namespace

namespace Internal
{

std::string BuildPayload(const Info& info)
{
    std::string payload;
    payload += "edition=";
    payload += (info.level == Level::Pro) ? "pro" : "basic";
    payload += ";licensee=" + Sanitize(info.licensee);
    payload += ";issued=" + Sanitize(info.issued);
    payload += ";expires=" + Sanitize(info.expires);
    payload += ";machine=" + Sanitize(info.machine);
    payload += ";features=" + FeaturesField(info.level);
    return payload;
}

std::string SignCode(const std::string& payload)
{
    const std::string signature = EditionCrypto::HmacSha256(kLicenseKey, payload);
    return "IV1." +
           EditionCrypto::Base64UrlEncode(payload) + "." +
           EditionCrypto::Base64UrlEncode(signature);
}

bool VerifyCode(const std::string& code, Info& out, std::string& error)
{
    out = Info{};

    std::string payload;
    if (!DecodeAndVerify(code, payload, error)) {
        return false;
    }

    Info parsed;
    if (!ParsePayload(payload, parsed, error, true)) {
        out = parsed;
        return false;
    }

    out = parsed;
    error.clear();
    return true;
}

bool VerifySignature(const std::string& code, std::string& error)
{
    std::string payload;
    if (!DecodeAndVerify(code, payload, error)) {
        return false;
    }

    Info parsed;
    if (!ParsePayload(payload, parsed, error, false)) {
        return false;
    }

    error.clear();
    return true;
}

} // namespace Internal

bool Initialize()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_info = Info{};
    g_initialized = true;

    const std::string path = LicensePath();
    std::ifstream file(path);
    if (!file.is_open()) {
        g_info.error = "no license file";
        return false;
    }

    std::string code;
    std::getline(file, code);

    Info info;
    std::string error;
    if (!Internal::VerifyCode(code, info, error)) {
        g_info = info;
        g_info.error = error;
        return false;
    }

    g_info = info;
    return true;
}

bool Activate(const std::string& code)
{
    std::lock_guard<std::mutex> lock(g_mutex);

    Info info;
    std::string error;
    if (!Internal::VerifyCode(code, info, error)) {
        g_info = info;
        g_info.error = error;
        return false;
    }

    {
        const std::string path = LicensePath();
        std::ofstream file(path, std::ios::trunc);
        if (file.is_open()) {
            file << Trim(code) << "\n";
        }
    }

    g_info = info;
    g_initialized = true;
    return true;
}

bool ActivateFromFile(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }
    std::string code;
    std::getline(file, code);
    return Activate(code);
}

const Info& Get()
{
    if (!g_initialized) {
        // Best-effort lazy initialization; keeps read-only callers simple.
        Initialize();
    }
    return g_info;
}

Level GetLevel()
{
    return Get().level;
}

bool IsPro()
{
    return Get().level == Level::Pro;
}

bool HasFeature(Feature feature)
{
    switch (feature)
    {
    case Feature::Batch:
        // Batch processing is available in both editions. Basic edition batch
        // jobs are CPU-only because the GPU switch stays off outside Pro.
        return true;
    case Feature::Gpu:
    case Feature::ImageAccelerate:
        return IsPro();
    default:
        return false;
    }
}

std::string LicensePath()
{
    if (const char* overridePath = std::getenv("IV_LICENSE_PATH")) {
        if (overridePath[0] != '\0') {
            return overridePath;
        }
    }
    const std::string dir = ExecutableDir();
    if (!dir.empty()) {
        return dir + "/license.lic";
    }
    return "license.lic";
}

} // namespace Edition
