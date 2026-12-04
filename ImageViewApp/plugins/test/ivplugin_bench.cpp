// ivplugin-bench: drives a real image plugin through the out-of-process host
// runtime and reports per-call latency.
//
// It exists to measure the cost of the host <-> sandbox transfer path, which is
// invisible from the GUI (a single batch job hides pipe, copy and PCIe costs in
// one number). Run it before and after touching imageplugin_host.cpp /
// ivplugin_host.cpp.
//
// Usage:
//   ivplugin-bench [--plugin PATH] [--sandbox PATH] [--w N] [--h N]
//                  [--scale 2|4] [--iters N] [--preset hq-a] [--arena]
//                  [--pad N] [--padout N]
//
// --arena places the source and target planes in the shared arena, which is the
// zero-copy path the app itself uses: the pixels are written once locally and
// never travel through the pipes. Without it the host stages them into the arena
// (one copy in, one copy out), so the difference between the two runs is the
// cost this mode removes.
//
// --pad / --padout add N pixels of row padding to the source / destination
// buffer and advertise the resulting stride. The checksum is computed over the
// valid pixels only, so a padded run must reproduce the padded-off checksum -
// that is what proves stride handling is a pure addressing change.
//
// Defaults resolve the sandbox and the plugin next to this executable, the same
// way ImagePluginClient does.

#include "imageplugin/configs.h"
#include "imageplugin/host.h"
#include "imageplugin/types.h"
#include "imageplugin_client.h"
#include "plugin_wire_ext.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <unistd.h>
#endif

namespace
{
    std::string ExecutableDir()
    {
#ifdef _WIN32
        char buffer[MAX_PATH] = {};
        DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
        std::string path(buffer, length);
#else
        char buffer[4096] = {};
        ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        std::string path = length > 0 ? std::string(buffer, length)
            : std::string();
#endif
        const size_t slash = path.find_last_of("\\/");
        return slash == std::string::npos ? std::string(".")
                                          : path.substr(0, slash);
    }

    std::string Join(const std::string& a, const std::string& b)
    {
        if (a.empty())
            return b;
        if (b.empty())
            return a;
        const char last = a.back();
        return (last == '/' || last == '\\') ? a + b : a + "/" + b;
    }

    int PresetIndex(const std::string& preset)
    {
        if (preset == "hq-a") return IVP_SCALE_PRESET_HQ_A;
        if (preset == "hq-b") return IVP_SCALE_PRESET_HQ_B;
        if (preset == "hq-c") return IVP_SCALE_PRESET_HQ_C;
        if (preset == "hq-d") return IVP_SCALE_PRESET_HQ_D;
        if (preset == "fast-a") return IVP_SCALE_PRESET_FAST_A;
        if (preset == "fast-b") return IVP_SCALE_PRESET_FAST_B;
        if (preset == "fast-c") return IVP_SCALE_PRESET_FAST_C;
        if (preset == "fast-d") return IVP_SCALE_PRESET_FAST_D;
        return IVP_SCALE_PRESET_HQ_A;
    }

    void FillRgba(IvpHostBuffer& buffer, uint32_t role, unsigned char* data,
                  int width, int height, size_t stride = 0)
    {
        const size_t rowBytes = static_cast<size_t>(width) * 4;
        const size_t rowStride = stride != 0 ? stride : rowBytes;
        std::memset(&buffer, 0, sizeof(buffer));
        buffer.struct_size = sizeof(buffer);
        buffer.desc.struct_size = sizeof(IvpBufferDesc);
        buffer.desc.role = role;
        buffer.desc.format = IVP_FORMAT_RGBA8;
        buffer.desc.width = width;
        buffer.desc.height = height;
        buffer.desc.channels = 4;
        buffer.desc.stride = rowStride;
        buffer.desc.size = static_cast<uint64_t>(rowStride) * height;
        buffer.input = role == IVP_ROLE_INPUT ? data : nullptr;
        buffer.output = role == IVP_ROLE_OUTPUT ? data : nullptr;
    }

    double NowMs()
    {
        using clock = std::chrono::steady_clock;
        return std::chrono::duration<double, std::milli>(
            clock::now().time_since_epoch()).count();
    }

    // Deterministic RGBA pattern; deterministic so the checksum can be compared
    // between runs and between the two transfer modes.
    void FillPattern(unsigned char* base, int w, int h)
    {
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                unsigned char* p = base + (static_cast<size_t>(y) * w + x) * 4;
                p[0] = static_cast<unsigned char>((x * 255) / w);
                p[1] = static_cast<unsigned char>((y * 255) / h);
                p[2] = static_cast<unsigned char>(((x ^ y) * 255) / w);
                p[3] = 255;
            }
        }
    }

    // Same pattern with an arbitrary row pitch; padding bytes are left as-is so
    // a stray read of the padding cannot masquerade as valid pixels.
    void FillPatternStrided(unsigned char* base, size_t stride, int w, int h)
    {
        for (int y = 0; y < h; ++y)
        {
            unsigned char* row = base + static_cast<size_t>(y) * stride;
            for (int x = 0; x < w; ++x)
            {
                unsigned char* p = row + static_cast<size_t>(x) * 4;
                p[0] = static_cast<unsigned char>((x * 255) / w);
                p[1] = static_cast<unsigned char>((y * 255) / h);
                p[2] = static_cast<unsigned char>(((x ^ y) * 255) / w);
                p[3] = 255;
            }
        }
    }

    uint64_t SampleChecksum(const unsigned char* base, size_t bytes)
    {
        uint64_t sum = 0;
        for (size_t k = 0; k < bytes; k += 4099)
            sum += base[k];
        return sum;
    }

    // Checksum over the *valid* pixels of a possibly padded buffer. Sampling is
    // defined on the virtual concatenation of the rows, so the value does not
    // depend on the row pitch and a padded run can be compared with a tight one.
    uint64_t SampleChecksumRows(const unsigned char* base, size_t rowBytes,
                                size_t stride, int height)
    {
        const size_t total = rowBytes * static_cast<size_t>(height);
        uint64_t sum = 0;
        for (size_t k = 0; k < total; k += 4099)
        {
            const size_t row = k / rowBytes;
            const size_t offset = k % rowBytes;
            sum += base[row * stride + offset];
        }
        return sum;
    }

    // Drives the public client API the way the app does: both planes come from
    // the shared arena, so nothing is copied on either side of the process
    // boundary.
    int RunClient(int srcW, int srcH, int factor, int iters,
        const std::string& preset)
    {
        using namespace Application::Plugins;

        ImagePluginClient& client = GetImagePluginClient();
        if (!client.Initialize())
        {
            std::fprintf(stderr, "ivplugin-bench: %s\n",
                client.LastError().c_str());
            return 3;
        }

        const int dstW = srcW * factor;
        const int dstH = srcH * factor;
        const size_t srcBytes = static_cast<size_t>(srcW) * srcH * 4;
        const size_t dstBytes = static_cast<size_t>(dstW) * dstH * 4;

        unsigned char* in = client.AllocateArena(srcBytes);
        unsigned char* out = client.AllocateArena(dstBytes);
        if (in == nullptr || out == nullptr)
        {
            std::fprintf(stderr,
                "ivplugin-bench: shared arena unavailable "
                "(set IMAGEVIEWER_PLUGIN_ARENA_MB to enable it)\n");
            return 5;
        }

        std::printf("job      : %dx%d -> %dx%d RGBA8, iters %d, preset %s\n",
            srcW, srcH, dstW, dstH, iters, preset.c_str());
        std::printf("transfer : client API, arena-backed planes (zero copy)\n");

        FillPattern(in, srcW, srcH);

        ScaleParams params;
        params.preset = preset;
        int failures = 0;
        for (int i = 0; i < iters; ++i)
        {
            std::memset(out, 0, dstBytes);
            std::string error;
            const double t0 = NowMs();
            const bool ok = client.Scale(in, srcW, srcH, out, dstW, dstH,
                params, error);
            const double t1 = NowMs();
            if (!ok)
            {
                std::fprintf(stderr, "ivplugin-bench: call %d failed: %s\n",
                    i, error.c_str());
                ++failures;
                break;
            }
            std::printf("iter %2d: %8.2f ms  checksum=%llu\n", i, t1 - t0,
                static_cast<unsigned long long>(
                    SampleChecksum(out, dstBytes)));
        }

        client.ReleaseArena(in);
        client.ReleaseArena(out);
        client.Shutdown();
        return failures == 0 ? 0 : 4;
    }
} // namespace

int main(int argc, char** argv)
{
    std::string exeDir = ExecutableDir();
    std::string sandbox = Join(exeDir, "ivplugin-host.exe");
    std::string plugin = Join(Join(exeDir, "plugins/imagegl"),
        "imagegl_plugin.dll");
    int srcW = 1920;
    int srcH = 1080;
    int factor = 2;
    int iters = 5;
    std::string preset = "hq-a";
    int timeoutMs = 300000;
    bool useArena = false;
    bool useClient = false;
    int padIn = 0;
    int padOut = 0;
    bool opConvert = false;

    for (int i = 1; i < argc; ++i)
    {
        const bool hasNext = (i + 1 < argc);
        if (std::strcmp(argv[i], "--plugin") == 0 && hasNext)
            plugin = argv[++i];
        else if (std::strcmp(argv[i], "--sandbox") == 0 && hasNext)
            sandbox = argv[++i];
        else if (std::strcmp(argv[i], "--w") == 0 && hasNext)
            srcW = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--h") == 0 && hasNext)
            srcH = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--scale") == 0 && hasNext)
            factor = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--iters") == 0 && hasNext)
            iters = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--preset") == 0 && hasNext)
            preset = argv[++i];
        else if (std::strcmp(argv[i], "--timeout") == 0 && hasNext)
            timeoutMs = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--arena") == 0)
            useArena = true;
        else if (std::strcmp(argv[i], "--pad") == 0 && hasNext)
            padIn = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--padout") == 0 && hasNext)
            padOut = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--client") == 0)
            useClient = true;
        else if (std::strcmp(argv[i], "--op") == 0 && hasNext &&
                 std::strcmp(argv[++i], "convert") == 0)
            opConvert = true;
    }
    if (srcW <= 0 || srcH <= 0 || (factor != 2 && factor != 4) || iters <= 0 ||
        padIn < 0 || padOut < 0)
    {
        std::fprintf(stderr, "ivplugin-bench: bad arguments\n");
        return 2;
    }
    if ((padIn != 0 || padOut != 0) && (useClient || useArena))
    {
        std::fprintf(stderr,
            "ivplugin-bench: --pad/--padout only apply to the streaming path\n");
        return 2;
    }
    if (useClient)
        return RunClient(srcW, srcH, factor, iters, preset);

    const int dstW = srcW * factor;
    const int dstH = srcH * factor;

    IvpHostOptions options{};
    options.struct_size = sizeof(options);
    options.helper_executable = sandbox.c_str();
    options.plugin_path = plugin.c_str();
    options.connect_timeout_ms = 5000;
    options.invoke_timeout_ms = static_cast<uint32_t>(timeoutMs);
    options.max_payload_bytes = 0;
    options.flags = 0;

    IvpHost* host = nullptr;
    IvpStatus status = ivp_host_create(&options, &host);
    if (status != IVP_STATUS_OK || host == nullptr)
    {
        std::fprintf(stderr, "ivplugin-bench: spawn failed (%d)\n",
            static_cast<int>(status));
        return 3;
    }

    IvpHostInfo info{};
    info.struct_size = sizeof(info);
    ivp_host_info(host, &info);
    std::printf("plugin   : %s %s (abi %u, caps 0x%08x)\n",
        info.plugin_name, info.plugin_version, info.plugin_abi_version,
        info.capabilities);
    std::printf("sandbox  : pid %u\n", info.child_pid);
    std::printf("job      : %dx%d -> %dx%d %s, iters %d%s\n",
        srcW, srcH, dstW, dstH,
        opConvert ? "RGBA8 format convert" : "RGBA8 scale",
        iters, opConvert ? "" : (", preset " + preset).c_str());

    const size_t srcRowBytes = static_cast<size_t>(srcW) * 4;
    const size_t dstRowBytes = static_cast<size_t>(dstW) * 4;
    const size_t srcStride = (padIn != 0) ? srcRowBytes + padIn * 4 : srcRowBytes;
    const size_t dstStride = (padOut != 0) ? dstRowBytes + padOut * 4 : dstRowBytes;
    if (padIn != 0 || padOut != 0)
        std::printf("stride   : in %llu B/row, out %llu B/row (padded)\n",
            static_cast<unsigned long long>(srcStride),
            static_cast<unsigned long long>(dstStride));

    std::vector<unsigned char> src(srcStride * static_cast<size_t>(srcH));
    if (padIn != 0)
        FillPatternStrided(src.data(), srcStride, srcW, srcH);
    else
        FillPattern(src.data(), srcW, srcH);
    std::vector<unsigned char> dst(dstStride * static_cast<size_t>(dstH), 0);

    unsigned char* srcPixels = src.data();
    unsigned char* dstPixels = dst.data();
    if (useArena)
    {
        unsigned char* arenaIn = static_cast<unsigned char*>(
            ivp_host_arena_alloc(host, src.size()));
        unsigned char* arenaOut = static_cast<unsigned char*>(
            ivp_host_arena_alloc(host, dst.size()));
        if (arenaIn != nullptr && arenaOut != nullptr)
        {
            srcPixels = arenaIn;
            dstPixels = arenaOut;
            FillPattern(srcPixels, srcW, srcH);
        }
        else
        {
            if (arenaIn != nullptr)
                ivp_host_arena_free(host, arenaIn);
            if (arenaOut != nullptr)
                ivp_host_arena_free(host, arenaOut);
            std::printf("transfer : arena unavailable (streaming fallback)\n");
            useArena = false;
        }
    }

    IvpScaleConfig config{};
    config.struct_size = sizeof(config);
    config.enabled = 1;
    config.preset = PresetIndex(preset);
    config.backend = IVP_BACKEND_AUTO;
    config.allow_approximate = 1;
    config.max_texture_mb = 0;
    config.debug_log = 0;

    IvpFormatConvertConfig convertConfig{};
    convertConfig.struct_size = sizeof(convertConfig);
    convertConfig.src_format = IVP_FORMAT_RGBA8;
    convertConfig.dst_format = IVP_FORMAT_RGBA8;
    convertConfig.width = srcW;
    convertConfig.height = srcH;

    IvpHostBuffer buffers[2];
    FillRgba(buffers[0], IVP_ROLE_INPUT, srcPixels, srcW, srcH, srcStride);
    FillRgba(buffers[1], IVP_ROLE_OUTPUT, dstPixels, dstW, dstH, dstStride);

    IvpInvokeCall call{};
    call.struct_size = sizeof(call);
    call.opcode = opConvert ? IVP_OP_FORMAT_CONVERT : IVP_OP_SCALE;
    call.config_kind = opConvert ? IVP_CONFIG_FORMAT_CONVERT : IVP_CONFIG_SCALE;
    call.config_size = opConvert ? sizeof(convertConfig) : sizeof(config);
    call.config = opConvert ? static_cast<const void*>(&convertConfig)
                            : static_cast<const void*>(&config);
    call.buffer_count = 2;
    call.buffers = buffers;

    const uint64_t inBytes = buffers[0].desc.size;
    const uint64_t outBytes = buffers[1].desc.size;

    for (int i = 0; i < iters; ++i)
    {
        FillRgba(buffers[0], IVP_ROLE_INPUT, srcPixels, srcW, srcH, srcStride);
        FillRgba(buffers[1], IVP_ROLE_OUTPUT, dstPixels, dstW, dstH, dstStride);
        std::memset(dstPixels, 0, dst.size());

        IvpInvokeResult result{};
        result.struct_size = sizeof(result);

        const double t0 = NowMs();
        status = ivp_host_invoke(host, &call, &result);
        const double t1 = NowMs();

        if (status != IVP_STATUS_OK || result.plugin_status != IVP_STATUS_OK)
        {
            std::fprintf(stderr,
                "ivplugin-bench: call %d failed: transport %d plugin %d %s\n",
                i, static_cast<int>(status),
                static_cast<int>(result.plugin_status), result.error_text);
            ivp_host_destroy(host);
            return 4;
        }

        // Coarse sanity check: an all-zero or unmodified buffer means the
        // pixels did not survive the round trip. Only valid pixels count, so the
        // value stays comparable when rows are padded.
        const uint64_t sum = SampleChecksumRows(dstPixels, dstRowBytes,
            dstStride, dstH);

        std::printf(
            "iter %2d: %8.2f ms  out.size=%llu  checksum=%llu\n",
            i, t1 - t0,
            static_cast<unsigned long long>(buffers[1].desc.size),
            static_cast<unsigned long long>(sum));
    }

    std::printf("bytes    : in %.2f MiB, out %.2f MiB\n",
        static_cast<double>(inBytes) / (1024.0 * 1024.0),
        static_cast<double>(outBytes) / (1024.0 * 1024.0));
    std::printf(
        "transfer : %s\n", useArena
            ? "shared arena, zero copy (no pixel bytes on the wire)"
            : "host stages pixels for the sandbox, one copy each way");

    ivp_host_destroy(host);
    return 0;
}
