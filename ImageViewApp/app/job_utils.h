#ifndef IMAGEVIEW_APP_JOB_UTILS_H
#define IMAGEVIEW_APP_JOB_UTILS_H

// Shared path helpers for the single-image and batch job workers.
//
// These functions are deliberately free of ImGui / i18n dependencies so they
// can be unit-tested from ImageViewTest.

#include <string>

namespace Application
{
    // Joins directory and name with the platform separator. Returns name when
    // directory is empty.
    std::string JoinDir(const std::string& directory,
        const std::string& name);

    // Returns the file stem (file name without directory and extension).
    // Falls back to "image" when the input has no usable name.
    std::string PathStem(const std::string& inputPath);

    // Returns the normalized source extension without a leading dot. May be
    // empty when the input path has no extension.
    std::string SourceExtension(const std::string& inputPath);

    // Returns the source extension including its leading dot and original
    // case. May be empty for paths without an extension.
    std::string SourceExtensionWithDot(const std::string& inputPath);

    // Rename templates use {name} for the original stem and {index} for the
    // zero-padded sequence number. Unknown placeholders are left untouched.
    std::string ExpandRenameTemplate(const std::string& nameTemplate,
        const std::string& stem, int index, int numberWidth);

    // Inserts "_<suffix>" before the extension. Used by the auto-number
    // conflict policy.
    std::string AppendRenameNumber(const std::string& fileName, int suffix);

    enum RenameNameError
    {
        RENAME_NAME_OK = 0,
        RENAME_NAME_EMPTY,
        RENAME_NAME_INVALID_CHAR,
        RENAME_NAME_TRAILING_DOT_OR_SPACE,
        RENAME_NAME_RESERVED,
        RENAME_NAME_TOO_LONG
    };

    // Validates a single file name (not a full path). Checks common Windows
    // restrictions so the plan behaves consistently on every platform.
    RenameNameError ValidateRenameFileName(const std::string& fileName);

    // Normalizes a path for comparison only: collapses a leading "./", uses
    // backward slashes on Windows and lowercases on Windows.
    std::string NormalizePathForCompare(const std::string& path);

    // Returns the normalized extension for a format value without a leading
    // dot. Falls back to the lowercased format name; may be empty.
    std::string FormatExtension(int format);

    // Returns the preferred output extension (without a dot):
    //   - outputFormat != 0: the format's extension, or "bin" when unknown;
    //   - outputFormat == 0: the source extension, or "png" when missing.
    std::string OutputExtension(const std::string& inputPath, int outputFormat);

    // Builds "<outputDir or source dir>/<stem><suffix>.<extension>".
    // The extension is normalized; empty extensions fall back to "bin".
    std::string BuildOutputPath(const std::string& inputPath,
        const std::string& outputDir, const std::string& suffix,
        const std::string& extension);

    // Scale-job convenience wrapper around BuildOutputPath.
    std::string BuildImageScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat,
        const std::string& suffix);

} // namespace Application

#endif // IMAGEVIEW_APP_JOB_UTILS_H
