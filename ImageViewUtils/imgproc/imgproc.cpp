#ifdef __linux__
#include <sys/time.h>
#include <unistd.h>
#else
#include <io.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <math.h>
#include "xgetopt.h"
#include "image.h"
#include "imageformat.h"
#include "inireader.h"
#include "edition_cli.h"

using namespace std;

struct MainContext
{
    string srcFile;
    string dstFile;
    string targetFormat;   // e.g. "jpeg", "png", "webp", "bmp", "tiff"
    int rotation;           // rotation angle (0-360), 0 = no rotation
    int dstWidth;          // target width (0 = auto)
    int dstHeight;         // target height (0 = auto)
    int scalePct;          // scale percentage (0 = not set)
    string configFile;
    bool verbose;
};

static int PrintHelp(void)
{
    printf("ImageViewUtils imgproc <options>\n");
    printf("  One-stop image processing tool: format conversion, rotation, scaling.\n");
    printf("\n");
    printf("  --in,-i        input file name (auto-detect format)\n");
    printf("  --out,-o       output file name (format auto-detected from extension)\n");
    printf("  --format,-f    target format (jpeg, png, webp, bmp, tiff, ppm, gif)\n");
    printf("                 (if not set, inferred from output file extension)\n");
    printf("  --rotate,-r    rotation angle in degrees (0/90/180/270, or arbitrary)\n");
    printf("  --width,-w     target width in pixels (maintains aspect ratio if only width set)\n");
    printf("  --height,-h    target height in pixels (maintains aspect ratio if only height set)\n");
    printf("  --scale,-s     scale percentage (1-200, e.g. 50 = half size)\n");
    printf("  --verbose,-v   verbose output\n");
    printf("  --help,-?      show this help\n");
    printf("\n");
    printf("<examples>\n");
    printf("  imgproc -i photo.jpg -o photo.webp\n");
    printf("  imgproc -i photo.png -o photo.jpg --rotate 90\n");
    printf("  imgproc -i photo.jpg -o thumb.jpg --width 320\n");
    printf("  imgproc -i photo.jpg -o photo.webp --rotate 90 --width 800 --format webp\n");
    printf("\n");
    printf("<supported output formats>\n");
    printf("  jpeg, png, bmp, tiff, ppm, gif, webp (if enabled), heif (if enabled)\n");
    return 0;
}

static string getExtension(const string& filename)
{
    size_t pos = filename.find_last_of(".");
    if (pos == string::npos) return "";
    string ext = filename.substr(pos);
    for (size_t i = 0; i < ext.size(); i++)
        ext[i] = static_cast<char>(tolower(ext[i]));
    return ext;
}

static string extToFormat(const string& ext)
{
    if (ext == ".jpg" || ext == ".jpeg") return "jpeg";
    if (ext == ".png")  return "png";
    if (ext == ".webp") return "webp";
    if (ext == ".bmp")  return "bmp";
    if (ext == ".tiff" || ext == ".tif") return "tiff";
    if (ext == ".ppm")  return "ppm";
    if (ext == ".gif")  return "gif";
    if (ext == ".heif" || ext == ".heic") return "heif";
    if (ext == ".avif") return "avif";
    return "";
}

static int formatToImgFormat(const string& format)
{
    string f = format;
    for (size_t i = 0; i < f.size(); i++)
        f[i] = static_cast<char>(toupper(f[i]));
    return Format::MapStringToFormat(f);
}

static MainContext* processCmdline(int argc, char* argv[])
{
    static MainContext mainCtx = {};
    int c;
    const struct xoption longOpts[] = {
        {"help",    xno_argument,       NULL, '?'},
        {"in",      xrequired_argument, NULL, 'i'},
        {"out",     xrequired_argument, NULL, 'o'},
        {"format",  xrequired_argument, NULL, 'f'},
        {"rotate",  xrequired_argument, NULL, 'r'},
        {"width",   xrequired_argument, NULL, 'w'},
        {"height",  xrequired_argument, NULL, 'h'},
        {"scale",   xrequired_argument, NULL, 's'},
        {"verbose", xno_argument,       NULL, 'v'},
        {NULL, xno_argument, NULL, 0}
    };
    int longIndex;

    while ((c = xgetopt_long(argc, argv, "i:o:f:r:w:h:s:v?", longOpts, &longIndex)) != EOF)
    {
        switch (c)
        {
        case 'i': mainCtx.srcFile = xoptarg; break;
        case 'o': mainCtx.dstFile = xoptarg; break;
        case 'f': mainCtx.targetFormat = xoptarg; break;
        case 'r': mainCtx.rotation = atoi(xoptarg); break;
        case 'w': mainCtx.dstWidth = atoi(xoptarg); break;
        case 'h': mainCtx.dstHeight = atoi(xoptarg); break;
        case 's': mainCtx.scalePct = atoi(xoptarg); break;
        case 'v': mainCtx.verbose = true; break;
        case '?':
            PrintHelp();
            exit(0);
        }
    }
    return &mainCtx;
}

int main(int argc, char** argv)
{
    EditionCli::Initialize();
    MainContext* ctx = processCmdline(argc, argv);

    if (ctx->srcFile.empty() || ctx->dstFile.empty())
    {
        fprintf(stderr, "Error: --in and --out are required\n");
        PrintHelp();
        return 1;
    }

    // ---- Step 1: Read input image (auto-detect format) ----
    if (ctx->verbose)
        printf("Reading: %s\n", ctx->srcFile.c_str());

    Image::Mat img = Image::ImRead(ctx->srcFile);
    if (img.Empty())
    {
        fprintf(stderr, "Error: failed to read image: %s\n", ctx->srcFile.c_str());
        return -103;
    }

    int srcW = img.Cols();
    int srcH = img.Rows();
    int channels = img.Channels();
    int format = (channels == 4) ? Format::IMAGE_FORMAT_RGBA : Format::IMAGE_FORMAT_RGB24;

    if (ctx->verbose)
        printf("Input: %dx%d, %d channel(s)\n", srcW, srcH, channels);

    // ---- Step 2: Determine output dimensions after rotation ----
    int rotAngle = ctx->rotation % 360;
    if (rotAngle < 0) rotAngle += 360;
    bool doRotate = (rotAngle != 0);

    int rotW = srcW, rotH = srcH;
    if (doRotate && (rotAngle == 90 || rotAngle == 270))
    {
        rotW = srcH;
        rotH = srcW;
    }

    // ---- Step 3: Determine output dimensions after scaling ----
    int outW = rotW, outH = rotH;

    if (ctx->scalePct > 0 && ctx->scalePct <= 200)
    {
        outW = rotW * ctx->scalePct / 100;
        outH = rotH * ctx->scalePct / 100;
        if (outW < 1) outW = 1;
        if (outH < 1) outH = 1;
    }
    else if (ctx->dstWidth > 0 && ctx->dstHeight > 0)
    {
        outW = ctx->dstWidth;
        outH = ctx->dstHeight;
    }
    else if (ctx->dstWidth > 0)
    {
        // Maintain aspect ratio based on width
        outW = ctx->dstWidth;
        outH = rotH * ctx->dstWidth / rotW;
        if (outH < 1) outH = 1;
    }
    else if (ctx->dstHeight > 0)
    {
        // Maintain aspect ratio based on height
        outH = ctx->dstHeight;
        outW = rotW * ctx->dstHeight / rotH;
        if (outW < 1) outW = 1;
    }

    bool doScale = (outW != rotW || outH != rotH);

    // ---- Step 4: Process the image ----
    unsigned char* srcData = img.Data();
    unsigned char* currentData = srcData;
    int currentW = srcW, currentH = srcH;
    bool needsFree = false;
    int ret = 0;

    // 4a: Rotation
    if (doRotate)
    {
        unsigned int dstSize = Format::CalculateImageSize(rotW, rotH, format);
        if (dstSize == 0)
        {
            // Fallback: calculate manually
            dstSize = (unsigned int)((size_t)rotW * rotH * channels);
        }
        unsigned char* rotData = (unsigned char*)malloc(dstSize);
        if (!rotData)
        {
            fprintf(stderr, "Error: out of memory for rotation buffer\n");
            if (needsFree) free(currentData);
            return -301;
        }

        ret = Image::ImRotate(currentW, currentH, currentData,
                                rotW, rotH, format, ctx->rotation, rotData);
        if (ret != 0)
        {
            fprintf(stderr, "Error: rotation failed: %d\n", ret);
            free(rotData);
            if (needsFree) free(currentData);
            return ret;
        }

        if (needsFree) free(currentData);
        currentData = rotData;
        currentW = rotW;
        currentH = rotH;
        needsFree = true;

        if (ctx->verbose)
            printf("Rotated: %d degrees -> %dx%d\n", ctx->rotation, currentW, currentH);
    }

    // 4b: Scaling
    if (doScale)
    {
        unsigned int dstSize = Format::CalculateImageSize(outW, outH, format);
        if (dstSize == 0)
            dstSize = (unsigned int)((size_t)outW * outH * channels);
        unsigned char* scaleData = (unsigned char*)malloc(dstSize);
        if (!scaleData)
        {
            fprintf(stderr, "Error: out of memory for scale buffer\n");
            if (needsFree) free(currentData);
            return -301;
        }

        ret = Image::ImScale(currentW, currentH, currentData,
                               outW, outH, format, scaleData);
        if (ret != 0)
        {
            fprintf(stderr, "Error: scaling failed: %d\n", ret);
            free(scaleData);
            if (needsFree) free(currentData);
            return ret;
        }

        if (needsFree) free(currentData);
        currentData = scaleData;
        currentW = outW;
        currentH = outH;
        needsFree = true;

        if (ctx->verbose)
            printf("Scaled: %dx%d -> %dx%d\n", rotW, rotH, currentW, currentH);
    }

    // ---- Step 5: Write output file ----
    // Determine output format
    string outFormat = ctx->targetFormat;
    if (outFormat.empty())
    {
        string ext = getExtension(ctx->dstFile);
        outFormat = extToFormat(ext);
    }

    if (ctx->verbose)
        printf("Writing: %s (%s) %dx%d\n", ctx->dstFile.c_str(),
               outFormat.empty() ? "auto" : outFormat.c_str(), currentW, currentH);

    // Create a Mat wrapping the result data
    Image::Mat resultMat(currentW, currentH, format, currentData);

    int outImgFormat = Format::IMAGE_FORMAT_NONE;
    if (!outFormat.empty())
        outImgFormat = formatToImgFormat(outFormat);

    ret = Image::ImWrite(ctx->dstFile, resultMat, outImgFormat);
    if (ret != 0)
    {
        fprintf(stderr, "Error: failed to write output: %s (err=%d)\n",
                ctx->dstFile.c_str(), ret);
        if (needsFree) free(currentData);
        return ret;
    }

    if (ctx->verbose)
        printf("Done: %s\n", ctx->dstFile.c_str());

    if (needsFree) free(currentData);
    return 0;
}