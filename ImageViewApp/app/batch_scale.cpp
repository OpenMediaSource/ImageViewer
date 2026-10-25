// Batch image scaling mode - worker and ImGui panel.
//
// Source decoding / conversion / encoding reuses the shared image_loader core.
// Scaling itself uses the CPU implementation in ImageProcess so batch runs are
// deterministic and never touch the OpenGL context.

#include "batch_scale.h"

#include "app.h"
#include "i18n.h"
#include "image_loader.h"

#include "image.h"
#include "imageformat.h"
#include "imageprocess.h"
#include "imageutils.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>

namespace Application
{
    static const int kMaxScaleDimension = 16384;
    static const char* kScaledSuffix = "_scaled";

    static bool IsRawInputFormat(int format)
    {
        return Format::IsYUVFormat(format) || Format::IsRGBFormat(format) ||
            Format::IsRAWFormat(format) || Format::IsGRAYFormat(format);
    }

    static std::string Lowercase(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    static std::string JoinPath(const std::string& directory,
        const std::string& name)
    {
#ifdef _WIN32
        const char separator = '\\';
#else
        const char separator = '/';
#endif
        if (directory.empty())
            return name;
        const char last = directory.back();
        if (last == '/' || last == '\\')
            return directory + name;
        return directory + separator + name;
    }

    static std::string OutputExtension(const std::string& inputPath, int format)
    {
        std::string extension = ImageUtils::GetFileExtension(inputPath);
        if (!extension.empty())
            return extension;

        const std::vector<std::string> extensions =
            Format::GetExtensionsFromFormat(format);
        if (!extensions.empty())
            return extensions.front();

        extension = Format::MapFormatToString(format);
        if (!extension.empty())
            return Lowercase(extension);
        return "bin";
    }

    static std::string BuildOutputPath(const BatchScaleContext* batchCtx,
        const std::string& inputPath)
    {
        std::string fileName = ImageUtils::GetFileName(inputPath);
        const size_t dot = fileName.find_last_of('.');
        std::string stem = (dot == std::string::npos || dot == 0)
            ? fileName : fileName.substr(0, dot);
        if (stem.empty())
            stem = "image";

        const std::string extension = OutputExtension(inputPath,
            batchCtx->batchInputFormat);
        return JoinPath(batchCtx->batchOutputDir,
            stem + kScaledSuffix + "." + extension);
    }

    static std::string BuildScanSignature(const BatchScaleContext* batchCtx)
    {
        std::string signature = batchCtx->batchInputDir;
        signature += '\n';
        signature += batchCtx->batchOutputDir;
        signature += '\n';
        signature += std::to_string(batchCtx->batchInputFormat);
        if (IsRawInputFormat(batchCtx->batchInputFormat))
        {
            signature += '\n';
            signature += std::to_string(batchCtx->batchInputWidth);
            signature += 'x';
            signature += std::to_string(batchCtx->batchInputHeight);
        }
        return signature;
    }

    static bool ComputeTargetSize(int srcWidth, int srcHeight,
        int targetWidth, int targetHeight, bool allowUpscale,
        int& dstWidth, int& dstHeight, std::string& errorMessage)
    {
        if (srcWidth <= 0 || srcHeight <= 0)
        {
            errorMessage = _T("Invalid source image dimensions");
            return false;
        }
        if (targetWidth <= 0 || targetHeight <= 0 ||
            targetWidth > kMaxScaleDimension || targetHeight > kMaxScaleDimension)
        {
            errorMessage = _T("Target size must be between 1 and 16384");
            return false;
        }

        double scale = std::min(static_cast<double>(targetWidth) / srcWidth,
            static_cast<double>(targetHeight) / srcHeight);
        if (!allowUpscale)
            scale = std::min(scale, 1.0);

        dstWidth = static_cast<int>(std::lround(srcWidth * scale));
        dstHeight = static_cast<int>(std::lround(srcHeight * scale));
        dstWidth = std::max(dstWidth, 1);
        dstHeight = std::max(dstHeight, 1);
        return true;
    }

    static void AdjustTargetSizeForFormat(int format, int& width, int& height)
    {
        int blockWidth = 0;
        int blockHeight = 0;
        if (Format::GetTiledBlockSize(format, blockWidth, blockHeight) &&
            blockWidth > 0 && blockHeight > 0)
        {
            width = std::max(blockWidth, (width / blockWidth) * blockWidth);
            height = std::max(blockHeight, (height / blockHeight) * blockHeight);
            return;
        }
        if (Format::IsYUVFormat(format))
        {
            // Sub-sampled YUV formats need chroma-aligned dimensions.
            width = std::max(2, width & ~1);
            height = std::max(2, height & ~1);
        }
    }

    static bool ScaleMat(const Image::Mat& src, int dstWidth, int dstHeight,
        int interpolation, Image::Mat& dst, std::string& errorMessage)
    {
        if (src.Empty())
        {
            errorMessage = _T("Empty source image");
            return false;
        }

        Image::Mat source = src;
        if (!source.IsContinuous())
            source = source.Clone();
        if (source.Empty())
        {
            errorMessage = _T("Failed to copy source image");
            return false;
        }

        Image::Mat result;
        try
        {
            result = Image::Mat(dstWidth, dstHeight,
                static_cast<Format::ImgFormat>(source.Format()));
        }
        catch (const std::exception& exception)
        {
            errorMessage = exception.what();
            return false;
        }
        if (result.Empty())
        {
            errorMessage = _T("Failed to allocate target image");
            return false;
        }

        ImageProcess::ImageBufferView srcView;
        srcView.data = source.Data();
        srcView.width = source.Cols();
        srcView.height = source.Rows();
        srcView.format = source.Format();

        ImageProcess::ImageBufferView dstView;
        dstView.data = result.Data();
        dstView.width = result.Cols();
        dstView.height = result.Rows();
        dstView.format = result.Format();

        ImageProcess::ScaleOptions options;
        options.borderMode = ImageProcess::BorderMode::Clamp;
        switch (interpolation)
        {
        case BatchScaleContext::SCALE_INTERPOLATION_NEAREST:
            options.interpolation = ImageProcess::Interpolation::Nearest;
            break;
        case BatchScaleContext::SCALE_INTERPOLATION_BILINEAR:
            options.interpolation = ImageProcess::Interpolation::Bilinear;
            break;
        default:
            options.interpolation = ImageProcess::Interpolation::Bicubic;
            break;
        }

        if (ImageProcess::ScaleImage(srcView, dstView, options) != 0)
        {
            errorMessage = _T("Image scaling failed");
            return false;
        }

        dst = result;
        return true;
    }

    static bool ScaleOneFile(
        const BatchScaleContext::JobSettings& job,
        const BatchScaleContext::BatchProStatus& status,
        std::string& errorMessage)
    {
        const bool rawInput = IsRawInputFormat(job.inputFormat);
        const bool yuvInput = Format::IsYUVFormat(job.inputFormat);
        int errorCode = 0;
        std::string readError;

        Image::Mat src = ReadSourceImage(status.inFile,
            job.inputFormat,
            rawInput ? job.inputWidth : 0,
            rawInput ? job.inputHeight : 0,
            0, errorCode, readError);
        if (src.Empty())
        {
            errorMessage = readError.empty()
                ? _T("Failed to read source image") : readError;
            return false;
        }

        int dstWidth = 0;
        int dstHeight = 0;
        if (!ComputeTargetSize(src.Cols(), src.Rows(),
            job.targetWidth, job.targetHeight,
            job.allowUpscale, dstWidth, dstHeight, errorMessage))
        {
            return false;
        }
        if (rawInput)
        {
            AdjustTargetSizeForFormat(job.inputFormat, dstWidth, dstHeight);
            if (Format::CalculateImageSize(dstWidth, dstHeight,
                job.inputFormat) == 0)
            {
                errorMessage = _T("Unsupported target size for raw format");
                return false;
            }
        }

        Image::Mat output;
        if (yuvInput)
        {
            Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
                errorCode, readError);
            if (rgba.Empty())
            {
                errorMessage = readError.empty()
                    ? _T("Failed to convert source image") : readError;
                return false;
            }

            Image::Mat scaledRgba;
            if (!ScaleMat(rgba, dstWidth, dstHeight,
                job.interpolation, scaledRgba, errorMessage))
            {
                return false;
            }

            output = ConvertImageMat(scaledRgba, src.Format(),
                errorCode, readError);
            if (output.Empty())
            {
                errorMessage = readError.empty()
                    ? _T("Failed to convert scaled image") : readError;
                return false;
            }
        }
        else if (!ScaleMat(src, dstWidth, dstHeight,
            job.interpolation, output, errorMessage))
        {
            return false;
        }

        if (!WriteImageFile(status.outFile, output,
            job.inputFormat, errorCode, readError))
        {
            errorMessage = readError.empty()
                ? _T("Failed to write output image") : readError;
            return false;
        }
        return true;
    }

    static void BatchScaleThreadProc(BatchScaleContext* batchCtx)
    {
        const int total = static_cast<int>(batchCtx->batchProStatus.size());
        batchCtx->batchTotal = total;
        batchCtx->batchCurrent = 0;
        batchCtx->batchProgress = 0;

        for (int index = 0; index < total; ++index)
        {
            if (!batchCtx->batchRunning.load())
                break;

            std::string errorMessage;
            const bool success = ScaleOneFile(batchCtx->job,
                batchCtx->batchProStatus[index], errorMessage);

            {
                std::lock_guard<std::mutex> lock(batchCtx->resultMutex);
                batchCtx->batchProStatus[index].proStatus = success
                    ? BatchScaleContext::kStatusSuccess
                    : BatchScaleContext::kStatusFailed;
                batchCtx->batchProStatus[index].errorMessage = errorMessage;
            }

            if (success)
                batchCtx->batchSuccessCount++;
            else
                batchCtx->batchFailCount++;

            batchCtx->batchCurrent = index + 1;
            batchCtx->batchProgress = total > 0
                ? ((index + 1) * 100) / total : 100;
        }

        batchCtx->batchRunning = false;
    }

    BatchScaleContext* CreateBatchScaleContext(
        const std::vector<int>& supportedFormats)
    {
        BatchScaleContext* batchCtx = new BatchScaleContext();
        batchCtx->supportedFormats = supportedFormats;

        for (int format : supportedFormats)
        {
            if (Format::IsYUVFormat(format) || Format::IsRGBFormat(format) ||
                Format::IsRAWFormat(format) || Format::IsGRAYFormat(format))
            {
                batchCtx->rawFormats.push_back(format);
            }
        }

        int rawIndex = Format::GetFormatIndexIn(batchCtx->rawFormats,
            Format::IMAGE_FORMAT_RGB24);
        if (rawIndex < 0)
            rawIndex = 0;
        if (!batchCtx->rawFormats.empty())
            batchCtx->rawInputFormat = batchCtx->rawFormats[rawIndex];
        batchCtx->lastInIdx = rawIndex;
        batchCtx->curInIdx = rawIndex;
        return batchCtx;
    }

    void DestroyBatchScaleContext(BatchScaleContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        batchCtx->batchRunning = false;
        if (batchCtx->batchThread.joinable())
            batchCtx->batchThread.join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    void RenderBatchScaleWindow(BatchScaleContext* batchCtx)
    {
        const bool running = batchCtx->batchRunning.load();
        const ImVec2 viewportSize = ImGui::GetMainViewport()->Size;
        const float menuBarHeight = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarHeight), ImGuiCond_Always);
        ImGui::SetNextWindowSize(
            ImVec2(viewportSize.x, viewportSize.y - menuBarHeight),
            ImGuiCond_Always);
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;
        char windowLabel[128];
        snprintf(windowLabel, sizeof(windowLabel), "%s##batchScale",
            _T("Batch Image Scale"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        auto renderInputDir = [&]() {
            ImGui::TextUnformatted(_T("Input Directory"));
            ImGui::SameLine();
            char inputDirBuf[512] = {};
            strncpy(inputDirBuf, batchCtx->batchInputDir.c_str(),
                sizeof(inputDirBuf) - 1);
            ImGui::PushItemWidth(400);
            if (ImGui::InputText("##batchScaleInputDir", inputDirBuf,
                sizeof(inputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
            {
                batchCtx->batchInputDir = inputDirBuf;
            }
            ImGui::PopItemWidth();
            ImGui::SameLine();
            if (ImGui::Button(_T("Browse##batchScaleInput")))
            {
                IGFD::FileDialogConfig config;
                config.path = batchCtx->batchInputDir.empty()
                    ? "." : batchCtx->batchInputDir;
                ImGuiFileDialog::Instance()->OpenDialog(
                    "BatchScaleInputDirDlgKey", _T("Choose Directory"),
                    nullptr, config);
            }
        };

        // ---- Source settings ----
        ImGui::SeparatorText(_T("Src Settings"));
        if (ImGui::BeginTabBar("##batchScaleFormatTabs"))
        {
            if (ImGui::BeginTabItem(_T("JPEG")))
            {
                batchCtx->batchInputFormat = Format::IMAGE_FORMAT_JPEG;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with JPEG extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("PNG")))
            {
                batchCtx->batchInputFormat = Format::IMAGE_FORMAT_PNG;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with PNG extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("TIFF")))
            {
                batchCtx->batchInputFormat = Format::IMAGE_FORMAT_TIFF;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with TIFF extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("WebP")))
            {
                batchCtx->batchInputFormat = Format::IMAGE_FORMAT_WEBP;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with WebP extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("YUV/RGB")))
            {
                renderInputDir();
                ImGui::SameLine();

                ImGui::TextUnformatted(_T("Width"));
                ImGui::SameLine();
                ImGui::PushItemWidth(100);
                ImGui::InputInt("##batchScaleRawWidth", &batchCtx->batchInputWidth);
                ImGui::PopItemWidth();
                batchCtx->batchInputWidth = std::max(1, std::min(
                    batchCtx->batchInputWidth, kMaxScaleDimension));

                ImGui::SameLine();
                ImGui::TextUnformatted(_T("Height"));
                ImGui::SameLine();
                ImGui::PushItemWidth(100);
                ImGui::InputInt("##batchScaleRawHeight", &batchCtx->batchInputHeight);
                ImGui::PopItemWidth();
                batchCtx->batchInputHeight = std::max(1, std::min(
                    batchCtx->batchInputHeight, kMaxScaleDimension));

                if (!batchCtx->rawFormats.empty())
                {
                    batchCtx->lastInIdx = std::max(0, std::min(
                        batchCtx->lastInIdx,
                        static_cast<int>(batchCtx->rawFormats.size()) - 1));
                    batchCtx->curInIdx = std::max(0, std::min(
                        batchCtx->curInIdx,
                        static_cast<int>(batchCtx->rawFormats.size()) - 1));

                    ImGui::SameLine();
                    ImGui::TextUnformatted(_T("Format"));
                    ImGui::SameLine();
                    const int previewFormat =
                        batchCtx->rawFormats[batchCtx->lastInIdx];
                    const std::string preview = Format::MapFormatToString(
                        previewFormat) + FormatCapabilitySuffix(previewFormat);
                    ImGui::PushItemWidth(140);
                    if (ImGui::BeginCombo("##batchScaleRawFormat",
                        preview.c_str()))
                    {
                        for (int item = 0;
                            item < static_cast<int>(batchCtx->rawFormats.size());
                            ++item)
                        {
                            const int format = batchCtx->rawFormats[item];
                            const bool selected =
                                batchCtx->curInIdx == item;
                            const std::string label =
                                Format::MapFormatToString(format) +
                                FormatCapabilitySuffix(format);
                            if (ImGui::Selectable(label.c_str(), selected))
                                batchCtx->curInIdx = item;
                            if (selected)
                                ImGui::SetItemDefaultFocus();
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::PopItemWidth();
                    if (batchCtx->lastInIdx != batchCtx->curInIdx)
                        batchCtx->rawInputFormat =
                        batchCtx->rawFormats[batchCtx->curInIdx];
                    batchCtx->lastInIdx = batchCtx->curInIdx;
                    batchCtx->batchInputFormat = batchCtx->rawInputFormat;
                }

                ImGui::SameLine();
                HelpMarker(_T("Raw pixel files use the selected width, height "
                    "and format"));
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        if (ImGuiFileDialog::Instance()->Display("BatchScaleInputDirDlgKey"))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                batchCtx->batchInputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        // ---- Scale settings ----
        ImGui::SeparatorText(_T("Scale Settings"));
        ImGui::TextUnformatted(_T("Target Width"));
        ImGui::SameLine();
        ImGui::PushItemWidth(100);
        ImGui::InputInt("##batchScaleTargetWidth", &batchCtx->targetWidth);
        ImGui::PopItemWidth();
        batchCtx->targetWidth = std::max(1, std::min(
            batchCtx->targetWidth, kMaxScaleDimension));

        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Target Height"));
        ImGui::SameLine();
        ImGui::PushItemWidth(100);
        ImGui::InputInt("##batchScaleTargetHeight", &batchCtx->targetHeight);
        ImGui::PopItemWidth();
        batchCtx->targetHeight = std::max(1, std::min(
            batchCtx->targetHeight, kMaxScaleDimension));

        ImGui::SameLine();
        ImGui::Checkbox(_T("Allow Upscale"), &batchCtx->allowUpscale);
        ImGui::SameLine();
        HelpMarker(_T("Images are scaled proportionally to fit inside the "
            "target box; aspect ratio is preserved."));

        const char* interpolationItems[] = {
            _T("Nearest"), _T("Bilinear"), _T("Bicubic")
        };
        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Interpolation"));
        ImGui::SameLine();
        ImGui::PushItemWidth(140);
        ImGui::Combo("##batchScaleInterpolation", &batchCtx->interpolation,
            interpolationItems, IM_COUNTOF(interpolationItems));
        ImGui::PopItemWidth();

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, batchCtx->batchOutputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##batchScaleOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            batchCtx->batchOutputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##batchScaleOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = batchCtx->batchOutputDir.empty()
                ? "." : batchCtx->batchOutputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "BatchScaleOutputDirDlgKey", _T("Choose Directory"),
                nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->Display("BatchScaleOutputDirDlgKey"))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                batchCtx->batchOutputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }
        ImGui::SameLine();
        ImGui::Text(_T("Naming: <name>%s.<original extension>"),
            kScaledSuffix);

        // ---- Scan / start / cancel ----
        ImGui::SeparatorText(_T("Dir Operation"));
        if (running)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)) && !running)
        {
            std::vector<BatchScaleContext::BatchProStatus> statuses;
            std::string message;
            if (!IsDirectoryPath(batchCtx->batchInputDir))
            {
                message = _T("Input directory does not exist.");
            }
            else if (!IsDirectoryPath(batchCtx->batchOutputDir))
            {
                message = _T("Output directory does not exist.");
            }
            else
            {
                const std::vector<std::string> extensions =
                    Format::GetExtensionsFromFormat(batchCtx->batchInputFormat);
                std::vector<std::string> files = ScanDirectoryByExtensions(
                    batchCtx->batchInputDir, extensions);
                std::sort(files.begin(), files.end());
                for (const auto& file : files)
                {
                    BatchScaleContext::BatchProStatus status;
                    status.inFile = file;
                    status.outFile = BuildOutputPath(batchCtx, file);
                    statuses.push_back(status);
                }
                if (statuses.empty())
                    message = _T("No matching files found.");
            }

            {
                std::lock_guard<std::mutex> lock(batchCtx->resultMutex);
                batchCtx->batchProStatus = statuses;
            }
            batchCtx->scanMessage = message;
            batchCtx->batchSuccessCount = 0;
            batchCtx->batchFailCount = 0;
            batchCtx->batchCurrent = 0;
            batchCtx->batchTotal = static_cast<int>(statuses.size());
            batchCtx->batchProgress = 0;
            batchCtx->scanSignature = BuildScanSignature(batchCtx);
        }
        if (running)
            ImGui::EndDisabled();

        const std::string liveSignature = BuildScanSignature(batchCtx);
        const bool scanMatches = !batchCtx->scanSignature.empty() &&
            batchCtx->scanSignature == liveSignature;
        const bool targetValid = batchCtx->targetWidth > 0 &&
            batchCtx->targetHeight > 0 &&
            batchCtx->targetWidth <= kMaxScaleDimension &&
            batchCtx->targetHeight <= kMaxScaleDimension;
        const bool canStart = !running && targetValid && scanMatches &&
            !batchCtx->batchProStatus.empty();

        const bool startDisabled = running || !canStart;
        if (startDisabled)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Scale"), ImVec2(200, 0)) && canStart)
        {
            if (batchCtx->batchThread.joinable())
                batchCtx->batchThread.join();

            batchCtx->job.inputFormat = batchCtx->batchInputFormat;
            batchCtx->job.inputWidth = batchCtx->batchInputWidth;
            batchCtx->job.inputHeight = batchCtx->batchInputHeight;
            batchCtx->job.targetWidth = batchCtx->targetWidth;
            batchCtx->job.targetHeight = batchCtx->targetHeight;
            batchCtx->job.allowUpscale = batchCtx->allowUpscale;
            batchCtx->job.interpolation = batchCtx->interpolation;

            {
                std::lock_guard<std::mutex> lock(batchCtx->resultMutex);
                for (auto& status : batchCtx->batchProStatus)
                {
                    status.proStatus = BatchScaleContext::kStatusNone;
                    status.errorMessage.clear();
                }
            }
            batchCtx->batchSuccessCount = 0;
            batchCtx->batchFailCount = 0;
            batchCtx->batchCurrent = 0;
            batchCtx->batchTotal = static_cast<int>(
                batchCtx->batchProStatus.size());
            batchCtx->batchProgress = 0;
            batchCtx->batchRunning = true;
            batchCtx->batchThread = std::thread(
                BatchScaleThreadProc, batchCtx);
        }
        if (startDisabled)
            ImGui::EndDisabled();

        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                batchCtx->batchRunning = false;
                if (batchCtx->batchThread.joinable())
                    batchCtx->batchThread.join();
            }
        }

        if (!targetValid)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                "%s", _T("Target size must be between 1 and 16384."));
        }
        else if (batchCtx->scanSignature.empty())
        {
            ImGui::TextUnformatted(_T("Scan Files first."));
        }
        else if (!scanMatches)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                "%s", _T("Settings changed. Scan Files again before starting."));
        }
        else if (!batchCtx->scanMessage.empty())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                "%s", batchCtx->scanMessage.c_str());
        }

        const int total = batchCtx->batchTotal.load();
        const int current = batchCtx->batchCurrent.load();
        ImGui::ProgressBar(static_cast<float>(batchCtx->batchProgress.load())
            / 100.0f, ImVec2(-1.0f, 0.0f));
        ImGui::Text(_T("%d / %d  Success: %d  Failed: %d"),
            current, total, batchCtx->batchSuccessCount.load(),
            batchCtx->batchFailCount.load());

        // ---- Result table ----
        ImGui::SeparatorText(_T("Scale Result"));
        if (!batchCtx->batchProStatus.empty())
        {
            const float textBaseHeight = ImGui::GetTextLineHeight();
            const ImVec2 outerSize = ImVec2(0.0f, textBaseHeight * 10);
            static const ImGuiTableFlags tableFlags =
                ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersV |
                ImGuiTableFlags_Resizable | ImGuiTableFlags_Reorderable |
                ImGuiTableFlags_Hideable;
            const int fileCount = static_cast<int>(
                batchCtx->batchProStatus.size());
            if (ImGui::BeginTable("##batchScaleProcessTable", 4,
                tableFlags, outerSize))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Src", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Dst", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_None);
                ImGui::TableHeadersRow();

                ImGuiListClipper clipper;
                clipper.Begin(fileCount);
                while (clipper.Step())
                {
                    for (int row = clipper.DisplayStart;
                        row < clipper.DisplayEnd; ++row)
                    {
                        int proStatus = BatchScaleContext::kStatusNone;
                        std::string errorMessage;
                        {
                            std::lock_guard<std::mutex> lock(
                                batchCtx->resultMutex);
                            proStatus =
                                batchCtx->batchProStatus[row].proStatus;
                            errorMessage =
                                batchCtx->batchProStatus[row].errorMessage;
                        }

                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%s",
                            batchCtx->batchProStatus[row].inFile.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::Text("%s",
                            batchCtx->batchProStatus[row].outFile.c_str());
                        ImGui::TableSetColumnIndex(2);
                        if (proStatus == BatchScaleContext::kStatusSuccess)
                        {
                            ImGui::TextColored(
                                ImVec4(0.45f, 0.9f, 0.45f, 1.0f),
                                "%s", _T("Success"));
                        }
                        else if (proStatus == BatchScaleContext::kStatusFailed)
                        {
                            ImGui::TextColored(
                                ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                                "%s", _T("Failed"));
                        }
                        else
                        {
                            ImGui::TextUnformatted(_T("Pending"));
                        }
                        ImGui::TableSetColumnIndex(3);
                        ImGui::Text("%s", errorMessage.c_str());
                    }
                }
                ImGui::EndTable();
            }
        }

        ImGui::End();
    }

} // namespace Application
