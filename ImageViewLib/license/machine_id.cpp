#include "machine_id.h"
#include "sha256.h"

#include <fstream>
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

std::string TrimLine(std::string value)
{
    while (!value.empty() &&
           (value.back() == '\n' || value.back() == '\r' ||
            value.back() == ' ' || value.back() == '\t')) {
        value.pop_back();
    }
    return value;
}

#ifdef _WIN32
std::string WindowsMachineGuid()
{
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "SOFTWARE\\Microsoft\\Cryptography",
                      0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) {
        return {};
    }
    char buffer[256] = {};
    DWORD size = static_cast<DWORD>(sizeof(buffer));
    DWORD type = 0;
    const LONG status = RegQueryValueExA(key, "MachineGuid", nullptr, &type,
                                         reinterpret_cast<LPBYTE>(buffer), &size);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS || type != REG_SZ) {
        return {};
    }
    return TrimLine(std::string(buffer));
}
#else
std::string LinuxMachineId()
{
    std::ifstream file("/etc/machine-id");
    if (!file.is_open()) {
        file.open("/var/lib/dbus/machine-id");
    }
    if (!file.is_open()) {
        return {};
    }
    std::string line;
    std::getline(file, line);
    return TrimLine(line);
}
#endif

} // namespace

std::string CurrentMachineId()
{
#ifdef _WIN32
    const std::string seed = WindowsMachineGuid();
#else
    const std::string seed = LinuxMachineId();
#endif
    if (seed.empty()) {
        return {};
    }
    // Truncate the hash so the raw platform identifier is never recoverable
    // from the license file.
    const std::string digest = EditionCrypto::Sha256Hex("ImageViewerMachine:" + seed);
    return digest.substr(0, 16);
}

} // namespace Edition
