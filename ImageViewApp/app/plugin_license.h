#ifndef IMAGEVIEW_APP_PLUGIN_LICENSE_H
#define IMAGEVIEW_APP_PLUGIN_LICENSE_H

// Read-only view of the license file a plugin loads from its own directory.
//
// This is not a license gate and must not be used as one: the signature,
// product tag and expiry are verified inside the plugin, which refuses every
// INVOKE when the check fails. The client has no public key and does not try to
// verify anything - it only surfaces the file the plugin will read, so the
// Plugin menu can show which license is in effect without asking the sandbox.
//
// Deliberately free of ImGui / i18n dependencies so it can be unit-tested.

#include <cstdint>
#include <string>

namespace Application
{
    // How a plugin's license file is located: the environment override the
    // plugin honours first, then the fixed name next to the plugin module.
    struct PluginLicenseFile
    {
        const char* pluginId; // registry id, e.g. "imagegl"
        const char* envVar;   // e.g. "IMAGEGL_LICENSE_FILE"
        const char* fileName; // e.g. "imagegl_plugin.lic"
    };

    // Returns the license descriptor for a plugin id, or nullptr when the
    // plugin keeps no license file (the menu then shows no license section).
    const PluginLicenseFile* FindPluginLicenseFile(const std::string& pluginId);

    struct PluginLicenseInfo
    {
        // The file was found and could be read. Fields below are then whatever
        // the issuer wrote; nothing here is authenticated.
        bool found = false;
        // Path came from the environment override, not the plugin directory.
        bool fromEnv = false;
        std::string path; // resolved path; filled even when the file is missing

        // Payload fields. Empty when the issuer did not write them. The
        // plugin requires an explicit type: "perpetual" licenses carry no
        // expires, "term" licenses must carry a valid one.
        std::string product;
        std::string licensee;
        std::string version;
        std::string issued;
        std::string type;
        std::string expires;

        uint64_t sizeBytes = 0;
        std::string modified; // local "YYYY-MM-DD hh:mm", empty when unknown

        // Why the lookup or the parse failed. When found is true this is a
        // warning (file is not a signed license), not an error.
        std::string error;
    };

    // Resolves and parses the license for `pluginModulePath` (the plugin DLL,
    // whose directory is the default license location).
    PluginLicenseInfo ReadPluginLicense(const std::string& pluginModulePath,
        const PluginLicenseFile& descriptor);

} // namespace Application

#endif // IMAGEVIEW_APP_PLUGIN_LICENSE_H
