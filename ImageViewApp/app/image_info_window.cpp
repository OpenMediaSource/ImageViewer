#include "app_common.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "image_info_window.h"
namespace Application
{
    // ------------------------------------------------------------------------
    // Image info panel: basic file/pixel info + parsed EXIF. Reads only cached
    // data from ImageContext (metadata is parsed on the loader thread), so the
    // UI thread never performs file IO here.
    // ------------------------------------------------------------------------
    static const char* MatDepthName(Image::MatDepth depth)
    {
        switch (depth)
        {
        case Image::CV_8U:  return _T("8-bit");
        case Image::CV_16S: return _T("16-bit int");
        case Image::CV_32S: return _T("32-bit int");
        case Image::CV_32F: return _T("32-bit float");
        case Image::CV_64F: return _T("64-bit float");
        default:            return _T("unknown");
        }
    }

    // Human-readable NCLX transfer function (technical names, not translated).
    static const char* HeifTransferName(int code)
    {
        switch (code)
        {
        case 1:  return "BT.709";
        case 13: return "sRGB";
        case 14: return "BT.2020 (10-bit)";
        case 15: return "BT.2020 (12-bit)";
        case 16: return "PQ (HDR10)";
        case 18: return "HLG";
        default: return nullptr;
        }
    }

    static std::string FormatUnixTime(long long seconds)
    {
        if (seconds <= 0) return std::string();
        std::time_t t = static_cast<std::time_t>(seconds);
        std::tm tmv = {};
#ifdef _WIN32
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        char buf[32] = {};
        if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv) == 0)
            return std::string();
        return std::string(buf);
    }

    static std::string AspectRatioString(int width, int height)
    {
        if (width <= 0 || height <= 0) return std::string();
        int a = width, b = height;
        while (b != 0)
        {
            const int t = a % b;
            a = b;
            b = t;
        }
        if (a <= 0) return std::string();
        char buf[64] = {};
        snprintf(buf, sizeof(buf), "%d:%d", width / a, height / a);
        return std::string(buf);
    }

    // Renders "label: value" only when value is non-empty. Returns true if a
    // row was drawn, so the caller can detect "no EXIF data".
    static bool InfoRow(const char* label, const std::string& value)
    {
        if (value.empty()) return false;
        ImGui::Text("%s: %s", _T(label), value.c_str());
        return true;
    }

    void RenderImageInfoWindow(ImageContext* imgCtx)
    {
        char windowTile[256] = {};
        {
            char display[128];
            sprintf(display, _T("ImageID %d Info"), imgCtx->imageID);
            snprintf(windowTile, sizeof(windowTile), "%s##imgInfo", display);
        }

        if (!ImGui::Begin(windowTile, &imgCtx->infoWindowOpen))
        {
            ImGui::End();
            return;
        }

        if (imgCtx->isLoading)
        {
            ImGui::TextUnformatted(_T("Loading..."));
            ImGui::End();
            return;
        }

        // ---- Basic info ---------------------------------------------------
        ImGui::TextUnformatted(_T("Basic"));
        ImGui::Separator();

        std::string fileName = imgCtx->path;
        const std::size_t slash = fileName.find_last_of("/\\");
        if (slash != std::string::npos)
            fileName = fileName.substr(slash + 1);
        InfoRow("File name", fileName);
        InfoRow("Full path", imgCtx->path);

        std::string ext;
        const std::size_t dot = fileName.find_last_of('.');
        if (dot != std::string::npos && dot + 1 < fileName.size())
            ext = fileName.substr(dot + 1);
        for (char& c : ext)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        InfoRow("Extension", ext);

        InfoRow("Format", Format::MapFormatToString(imgCtx->format));

        if (imgCtx->width > 0 && imgCtx->height > 0)
        {
            char buf[64] = {};
            snprintf(buf, sizeof(buf), "%d x %d", imgCtx->width, imgCtx->height);
            InfoRow("Pixel size", buf);
        }

        const int channels = !imgCtx->oriImage.Empty()
            ? imgCtx->oriImage.Channels() : imgCtx->channels;
        if (channels > 0)
            InfoRow("Channels", std::to_string(channels));
        if (!imgCtx->oriImage.Empty())
            InfoRow("Pixel depth",
                MatDepthName(static_cast<Image::MatDepth>(imgCtx->oriImage.Depth())));
        if (imgCtx->hbd.bitDepth > 8)
        {
            char bd[32] = {};
            snprintf(bd, sizeof(bd), "%d-bit", imgCtx->hbd.bitDepth);
            InfoRow("Bit depth", bd);
            const char* tf = HeifTransferName(imgCtx->hbdColor.transferCode);
            if (tf != nullptr)
                InfoRow("Transfer", tf);
        }
        InfoRow("Aspect ratio", AspectRatioString(imgCtx->width, imgCtx->height));

        if (!imgCtx->image.Empty())
        {
            const long long decoded =
                static_cast<long long>(imgCtx->image.Cols()) *
                static_cast<long long>(imgCtx->image.Rows()) *
                static_cast<long long>(imgCtx->image.ElemSize());
            InfoRow("Decoded size", FmtTransFormatBytes(decoded));
        }
        if (imgCtx->fileSize > 0)
            InfoRow("File size",
                FmtTransFormatBytes(static_cast<long long>(imgCtx->fileSize)));
        InfoRow("Modified", FormatUnixTime(imgCtx->fileMtime));

        // ---- EXIF ---------------------------------------------------------
        ImGui::Spacing();
        ImGui::TextUnformatted(_T("EXIF"));
        ImGui::Separator();

        const Image::ImageMetadata& meta = imgCtx->metadata;
        bool any = false;
        char buf[128] = {};

        any |= InfoRow("Camera make", meta.make);
        any |= InfoRow("Camera model", meta.model);
        any |= InfoRow("Lens", meta.lens);
        any |= InfoRow("Software", meta.software);
        any |= InfoRow("Artist", meta.artist);
        any |= InfoRow("Description", meta.description);
        any |= InfoRow("Date taken", meta.dateTimeOriginal);
        any |= InfoRow("Exposure time", meta.exposureTime);

        if (meta.fNumber > 0.0)
        {
            snprintf(buf, sizeof(buf), "f/%.1f", meta.fNumber);
            any |= InfoRow("Aperture", buf);
        }
        if (meta.isoSpeed > 0)
        {
            any |= InfoRow("ISO", std::to_string(meta.isoSpeed));
        }
        if (meta.focalLength > 0.0)
        {
            snprintf(buf, sizeof(buf), "%.1f mm", meta.focalLength);
            any |= InfoRow("Focal length", buf);
        }
        if (meta.focalLength35 > 0.0)
        {
            snprintf(buf, sizeof(buf), "%.0f mm", meta.focalLength35);
            any |= InfoRow("35mm equivalent", buf);
        }
        if (meta.orientation > 0)
        {
            any |= InfoRow("Orientation", std::to_string(meta.orientation));
        }
        any |= InfoRow("Color space", meta.colorSpace);
        any |= InfoRow("Comment", meta.comment);

        if (meta.gps.valid)
        {
            snprintf(buf, sizeof(buf), "%.6f, %.6f",
                meta.gps.latitude, meta.gps.longitude);
            any |= InfoRow("GPS", buf);
            if (meta.gps.hasAltitude)
            {
                snprintf(buf, sizeof(buf), "%.1f m", meta.gps.altitude);
                any |= InfoRow("Altitude", buf);
            }
        }

        if (!any)
            ImGui::TextUnformatted(_T("No EXIF data"));

        ImGui::End();
    }
}
