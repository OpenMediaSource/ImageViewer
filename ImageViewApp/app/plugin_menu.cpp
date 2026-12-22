#include "app_common.h"
#include "plugin_menu.h"

namespace Application
{
    // ---- Plugin license view ----
    // The sandbox verifies the license before every INVOKE, so this section is
    // informational only: it shows the file the plugin will read. That file is
    // parsed once per plugin and re-parsed on demand, because an open submenu
    // must not touch the disk every frame.
    struct PluginLicenseCacheEntry
    {
        std::string modulePath;
        PluginLicenseInfo license;
    };
    static std::map<std::string, PluginLicenseCacheEntry> g_pluginLicenseCache;

    void InvalidatePluginLicense(const std::string& pluginId)
    {
        g_pluginLicenseCache.erase(pluginId);
    }

    // Returns the cached license, re-reading it when the plugin module moved or
    // `refresh` is set. The reference stays valid across a refresh: the entry is
    // updated in place.
    static const PluginLicenseInfo& CachedPluginLicense(
        const Plugins::PluginInfo& info, const PluginLicenseFile& descriptor,
        bool refresh)
    {
        PluginLicenseCacheEntry& entry = g_pluginLicenseCache[info.id];
        if (refresh || entry.modulePath != info.path ||
            entry.license.path.empty())
        {
            entry.modulePath = info.path;
            entry.license = ReadPluginLicense(info.path, descriptor);
        }
        return entry.license;
    }

    static void RenderPluginLicenseSection(const Plugins::PluginInfo& info,
        const PluginLicenseFile& descriptor)
    {
        if (!ImGui::BeginMenu(_T("License")))
            return;

        const ImVec4 okColor(0.45f, 0.9f, 0.45f, 1.0f);
        const ImVec4 badColor(1.0f, 0.45f, 0.35f, 1.0f);

        // Refresh sits at the top so the click is applied before the values of
        // this frame are drawn.
        if (ImGui::MenuItem(_T("Refresh")))
            CachedPluginLicense(info, descriptor, true);
        const PluginLicenseInfo& lic =
            CachedPluginLicense(info, descriptor, false);

        ImGui::Separator();
        if (lic.found)
            ImGui::TextColored(okColor, "%s", _T("License file found"));
        else
            ImGui::TextColored(badColor, "%s", _T("License file not found"));
        ImGui::TextDisabled("%s", lic.path.c_str());
        if (lic.fromEnv)
            ImGui::TextDisabled(_T("Source: %s"), descriptor.envVar);

        ImGui::Separator();
        ImGui::Text(_T("Product: %s"),
            lic.product.empty() ? "-" : lic.product.c_str());
        ImGui::Text(_T("Licensee: %s"),
            lic.licensee.empty() ? "-" : lic.licensee.c_str());
        ImGui::Text(_T("Version: %s"),
            lic.version.empty() ? "-" : lic.version.c_str());
        ImGui::Text(_T("Issued: %s"),
            lic.issued.empty() ? "-" : lic.issued.c_str());
        // Unknown type values fall through i18n and render as written, so a
        // future type is still visible instead of collapsing into "-".
        ImGui::Text(_T("Type: %s"),
            lic.type.empty() ? "-" : _T(lic.type.c_str()));
        const char* expiresText = lic.expires.c_str();
        if (lic.expires.empty())
        {
            // A term license without expires is malformed; show "-" rather
            // than suggesting the license is perpetual.
            expiresText = lic.type == "term" ? "-" : _T("perpetual");
        }
        ImGui::Text(_T("Expires: %s"), expiresText);
        if (lic.sizeBytes != 0)
        {
            ImGui::Text(_T("Size: %llu bytes"),
                static_cast<unsigned long long>(lic.sizeBytes));
        }
        if (!lic.modified.empty())
            ImGui::Text(_T("Modified: %s"), lic.modified.c_str());

        if (!lic.error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, badColor);
            ImGui::TextWrapped("%s", lic.error.c_str());
            ImGui::PopStyleColor();
        }

        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text,
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", _T("Signature and expiry are verified by the "
            "plugin at run time; this page only shows the license file."));
        ImGui::PopStyleColor();
        ImGui::EndMenu();
    }    void RenderPluginMenu()
    {            if (ImGui::BeginMenu(_T("Plugin")))
            {
                IMGUI_APP_MARKER("Menu/Plugin");
                // A list of plugins, not a panel for one fixed plugin: every
                // entry below is one plugin instance and gets its own submenu,
                // so a second plugin only has to register itself. Nothing here
                // changes pipeline behaviour - the entry points stay in Image
                // Accelerate / Batch, so the menus cannot disagree.
                const std::vector<Plugins::PluginInfo> plugins =
                    Plugins::GetPluginRegistry().Snapshot();
                const ImVec4 okColor(0.45f, 0.9f, 0.45f, 1.0f);
                const ImVec4 badColor(1.0f, 0.45f, 0.35f, 1.0f);
                if (plugins.empty())
                {
                    ImGui::TextDisabled("%s", _T("No plugin registered"));
                }

                struct PluginOpRow
                {
                    uint32_t opcode;
                    const char* label;
                };
                static const PluginOpRow kOpRows[] = {
                    { IVP_OP_SCALE, "GPU Scale (Anime4K)" },
                    { IVP_OP_RESTORE, "Restore" },
                    { IVP_OP_DENOISE, "Bilateral Denoise" },
                    { IVP_OP_DEBLUR, "Deblur" },
                    { IVP_OP_POSTPROCESS, "Post-process" },
                    { IVP_OP_WATERMARK, "Watermark" },
                    { IVP_OP_SDR2HDR, "SDR to HDR" },
                    { IVP_OP_HDR2SDR, "HDR to SDR" },
                    { IVP_OP_FORMAT_CONVERT, "Format Convert" },
                };

                bool anyUnavailable = false;
                for (const Plugins::PluginInfo& info : plugins)
                {
                    if (!info.available)
                        anyUnavailable = true;
                    const char* display = info.name.empty()
                        ? info.id.c_str() : info.name.c_str();
                    char label[256];
                    snprintf(label, sizeof(label), "%s (%s)##plugin_%s",
                        display,
                        info.available ? _T("loaded") : _T("unavailable"),
                        info.id.c_str());
                    if (!ImGui::BeginMenu(label))
                        continue;

                    if (info.available)
                    {
                        ImGui::TextColored(okColor, "%s",
                            _T("Status: loaded"));
                    }
                    else
                    {
                        ImGui::TextColored(badColor, "%s",
                            _T("Status: unavailable"));
                        if (!info.error.empty())
                            ImGui::TextDisabled("%s", info.error.c_str());
                        else
                            ImGui::TextDisabled("%s",
                                _T("Image plugin unavailable"));
                    }

                    ImGui::Separator();
                    ImGui::Text(_T("Name: %s"),
                        info.name.empty() ? "-" : info.name.c_str());
                    ImGui::Text(_T("Version: %s"),
                        info.version.empty() ? "-" : info.version.c_str());
                    ImGui::Text(_T("Priority: %d"), info.priority);
                    if (info.available)
                    {
                        ImGui::Text(_T("ABI / protocol: %u / %u"),
                            info.abiVersion, info.protocolVersion);
                        ImGui::Text(_T("Sandbox PID: %u"), info.childPid);
                    }
                    ImGui::Text(_T("Capabilities: 0x%08X"),
                        info.capabilities);
                    if (ImGui::BeginMenu(_T("Paths")))
                    {
                        ImGui::TextDisabled("%s",
                            info.path.empty() ? _T("not found")
                                : info.path.c_str());
                        if (!info.sandboxPath.empty())
                            ImGui::TextDisabled("%s",
                                info.sandboxPath.c_str());
                        ImGui::EndMenu();
                    }

                    ImGui::Separator();
                    ImGui::TextDisabled("%s", _T("Capabilities"));
                    for (const PluginOpRow& row : kOpRows)
                    {
                        const bool has = info.available && row.opcode > 0 &&
                            row.opcode <= 31 &&
                            (info.capabilities &
                                (1u << (row.opcode - 1))) != 0;
                        ImGui::TextColored(has ? okColor : badColor,
                            "%s  %s", has ? _T("on") : _T("off"),
                            _T(row.label));
                    }

                    const PluginLicenseFile* licenseFile =
                        FindPluginLicenseFile(info.id);
                    if (licenseFile != nullptr)
                    {
                        ImGui::Separator();
                        RenderPluginLicenseSection(info, *licenseFile);
                    }

                    ImGui::Separator();
                    ImGui::BeginDisabled(!info.reload);
                    if (ImGui::MenuItem(_T("Reload")) && info.reload)
                    {
                        info.reload();
                        // The license file may have been fixed while running;
                        // a reload is the natural point to look at it again.
                        InvalidatePluginLicense(info.id);
                    }
                    ImGui::EndDisabled();
                    ImGui::EndMenu();
                }
                if (anyUnavailable)
                {
                    ImGui::Separator();
                    ImGui::TextDisabled("%s",
                        _T("Configure plugins/plugins.conf or put imagegl_plugin.dll in plugins/imagegl next to the app"));
                }
                ImGui::EndMenu();
            }
    }
}
