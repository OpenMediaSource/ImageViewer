#include "imageplugin_client.h"

#include "imageplugin/configs.h"
#include "imageplugin/host.h"
#include "imageplugin/types.h"
#include "plugin_format.h"
#include "plugin_wire_ext.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <utility>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <unistd.h>
#endif

namespace Application
{
    namespace Plugins
    {
        struct ImagePluginClientState
        {
            bool initialized = false;
            bool available = false;
            uint32_t capabilities = 0;
            IvpHost* host = nullptr;
            std::string error;
            std::mutex invokeMutex;
            // Format pairs that already failed in this process, so a batch does
            // not pay a sandbox round trip per file. Guarded separately from
            // invokeMutex so a support query never queues behind a long invoke.
            // 1 = supported, -1 = known failure.
            std::mutex supportMutex;
            std::map<uint64_t, int8_t> convertPairs;
        };

        namespace
        {
#ifdef _WIN32
            const char* kPluginFileName = "imagegl_plugin.dll";
            const char* kSandboxFileName = "ivplugin-host.exe";
#else
            const char* kPluginFileName = "libimagegl_plugin.so";
            const char* kSandboxFileName = "ivplugin-host";
#endif

            std::string ExecutableDir()
            {
#ifdef _WIN32
                char buffer[MAX_PATH] = {};
                DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
                std::string path(buffer, length);
#else
                char buffer[4096] = {};
                ssize_t length = readlink("/proc/self/exe", buffer,
                    sizeof(buffer) - 1);
                std::string path = length > 0 ? std::string(buffer, length)
                    : std::string();
#endif
                const size_t slash = path.find_last_of("\\/");
                if (slash == std::string::npos)
                    return ".";
                return path.substr(0, slash);
            }

            bool FileExists(const std::string& path)
            {
                std::ifstream file(path, std::ios::binary);
                return file.good();
            }

            std::string EnvOrEmpty(const char* name)
            {
                const char* value = std::getenv(name);
                return value != nullptr ? std::string(value) : std::string();
            }

            std::string JoinPath(const std::string& a, const std::string& b)
            {
                if (a.empty())
                    return b;
                if (b.empty())
                    return a;
                const char last = a.back();
                if (last == '/' || last == '\\')
                    return a + b;
                return a + "/" + b;
            }

            int ScalePresetIndex(const std::string& preset)
            {
                if (preset == "off") return IVP_SCALE_PRESET_OFF;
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

            bool FillBuffer(IvpHostBuffer& buffer, uint32_t role,
                const void* in, void* out, size_t bytes, int width, int height,
                uint32_t format, size_t stride)
            {
                if (width <= 0 || height <= 0 || bytes == 0)
                    return false;
                std::memset(&buffer, 0, sizeof(buffer));
                buffer.struct_size = sizeof(buffer);
                buffer.desc.struct_size = sizeof(IvpBufferDesc);
                buffer.desc.role = role;
                buffer.desc.format = format;
                buffer.desc.width = width;
                buffer.desc.height = height;
                buffer.desc.channels = IvpChannelsForFormat(format);
                buffer.desc.stride = stride;
                buffer.desc.size = static_cast<uint64_t>(bytes);
                buffer.input = role == IVP_ROLE_INPUT ? in : nullptr;
                buffer.output = role == IVP_ROLE_OUTPUT ? out : nullptr;
                return true;
            }

            bool FillRgbaBuffer(IvpHostBuffer& buffer, uint32_t role,
                const unsigned char* data, int width, int height)
            {
                if (width <= 0 || height <= 0)
                    return false;
                const size_t stride = static_cast<size_t>(width) * 4u;
                const size_t bytes = stride * static_cast<size_t>(height);
                return FillBuffer(buffer, role,
                    role == IVP_ROLE_INPUT ? data : nullptr,
                    role == IVP_ROLE_OUTPUT
                        ? const_cast<unsigned char*>(data) : nullptr,
                    bytes, width, height, IVP_FORMAT_RGBA8, stride);
            }

            uint64_t FormatPairKey(uint32_t src, uint32_t dst)
            {
                return (static_cast<uint64_t>(src) << 32) |
                    static_cast<uint64_t>(dst);
            }

            bool Invoke(ImagePluginClientState* state, IvpInvokeCall& call,
                IvpInvokeResult& result, std::string& error)
            {
                if (state == nullptr || state->host == nullptr)
                {
                    error = "image plugin is not available";
                    return false;
                }
                std::lock_guard<std::mutex> lock(state->invokeMutex);
                IvpStatus status = ivp_host_invoke(state->host, &call, &result);
                if (status != IVP_STATUS_OK)
                {
                    // A timeout kills the sandbox and a broken pipe means the
                    // child died; either way this IvpHost can never work again
                    // (shutdownDone is sticky). Drop it so the next Scale /
                    // Restore respawns a fresh sandbox instead of returning
                    // "transport error" until the app restarts.
                    if (status == IVP_STATUS_TIMEOUT ||
                        status == IVP_STATUS_IO_ERROR ||
                        status == IVP_STATUS_PROTOCOL_ERROR)
                    {
                        ivp_host_destroy(state->host);
                        state->host = nullptr;
                        state->available = false;
                        state->initialized = false;
                        state->error = status == IVP_STATUS_TIMEOUT
                            ? "image plugin timed out"
                            : "image plugin sandbox exited";
                    }
                    error = state->error.empty()
                        ? std::string("plugin transport error")
                        : state->error;
                    return false;
                }
                if (result.plugin_status != IVP_STATUS_OK)
                {
                    error = result.error_text[0] != '\0'
                        ? std::string(result.error_text)
                        : std::string("plugin operation failed");
                    return false;
                }
                return true;
            }
        } // namespace

        bool ImagePluginClient::Initialize()
        {
            if (state_ == nullptr)
                state_ = new ImagePluginClientState();
            if (state_->initialized)
                return state_->available;
            state_->initialized = true;

            const std::string exeDir = ExecutableDir();
            std::string sandbox = EnvOrEmpty("IMAGEVIEWER_PLUGIN_SANDBOX");
            if (sandbox.empty())
                sandbox = JoinPath(exeDir, kSandboxFileName);

            std::string plugin = EnvOrEmpty("IMAGEVIEWER_PLUGIN_DLL");
            if (plugin.empty())
            {
                const std::string dir = EnvOrEmpty("IMAGEVIEWER_PLUGIN_DIR");
                if (!dir.empty())
                    plugin = JoinPath(dir, kPluginFileName);
            }
            if (plugin.empty())
            {
                const std::string candidates[] = {
                    JoinPath(JoinPath(exeDir, "plugins/imagegl"), kPluginFileName),
                    JoinPath(JoinPath(exeDir, "plugins"), kPluginFileName)
                };
                for (const std::string& candidate : candidates)
                {
                    if (FileExists(candidate))
                    {
                        plugin = candidate;
                        break;
                    }
                }
            }

            if (plugin.empty() || !FileExists(plugin))
            {
                state_->error = "image plugin not found";
                return false;
            }
            if (!FileExists(sandbox))
            {
                state_->error = "ivplugin-host not found";
                return false;
            }

            IvpHostOptions options{};
            options.struct_size = sizeof(options);
            options.helper_executable = sandbox.c_str();
            options.plugin_path = plugin.c_str();
            options.connect_timeout_ms = 5000;
            options.invoke_timeout_ms = 120000;
            options.max_payload_bytes = 0;
            options.flags = 0;

            IvpHost* host = nullptr;
            IvpStatus status = ivp_host_create(&options, &host);
            if (status != IVP_STATUS_OK || host == nullptr)
            {
                state_->error = "failed to start image plugin sandbox";
                return false;
            }

            IvpHostInfo info{};
            info.struct_size = sizeof(info);
            if (ivp_host_info(host, &info) != IVP_STATUS_OK)
            {
                ivp_host_destroy(host);
                state_->error = "failed to query image plugin";
                return false;
            }

            state_->host = host;
            state_->capabilities = info.capabilities;
            state_->available = true;
            state_->error.clear();
            return true;
        }

        bool ImagePluginClient::Available() const
        {
            return state_ != nullptr && state_->available;
        }

        bool ImagePluginClient::HasOp(uint32_t opcode) const
        {
            if (!Available() || opcode == 0 || opcode > 31)
                return false;
            return (state_->capabilities & (1u << (opcode - 1))) != 0;
        }

        uint32_t ImagePluginClient::Capabilities() const
        {
            return state_ != nullptr ? state_->capabilities : 0;
        }

        const std::string& ImagePluginClient::LastError() const
        {
            static const std::string kEmpty;
            return state_ != nullptr ? state_->error : kEmpty;
        }

        bool ImagePluginClient::Scale(const unsigned char* rgba, int width,
            int height, unsigned char* out, int dstWidth, int dstHeight,
            const ScaleParams& params, std::string& error)
        {
            if (!Initialize() || !HasOp(IVP_OP_SCALE))
            {
                error = LastError().empty() ? "scale plugin unavailable"
                    : LastError();
                return false;
            }
            if (rgba == nullptr || out == nullptr)
            {
                error = "invalid buffer";
                return false;
            }

            IvpScaleConfig config{};
            config.struct_size = sizeof(config);
            config.enabled = 1;
            config.preset = ScalePresetIndex(params.preset);
            config.backend = IVP_BACKEND_AUTO;
            config.allow_approximate = params.allowApproximate ? 1 : 0;
            config.max_texture_mb = params.maxTextureMb;
            config.debug_log = 0;

            IvpHostBuffer buffers[2];
            if (!FillRgbaBuffer(buffers[0], IVP_ROLE_INPUT, rgba, width, height) ||
                !FillRgbaBuffer(buffers[1], IVP_ROLE_OUTPUT, out, dstWidth,
                    dstHeight))
            {
                error = "invalid dimensions";
                return false;
            }

            IvpInvokeCall call{};
            call.struct_size = sizeof(call);
            call.opcode = IVP_OP_SCALE;
            call.config_kind = IVP_CONFIG_SCALE;
            call.config_size = sizeof(config);
            call.config = &config;
            call.buffer_count = 2;
            call.buffers = buffers;

            IvpInvokeResult result{};
            result.struct_size = sizeof(result);
            return Invoke(state_, call, result, error);
        }

        bool ImagePluginClient::Restore(const unsigned char* rgba, int width,
            int height, unsigned char* out, int mode, std::string& error)
        {
            if (!Initialize() || !HasOp(IVP_OP_RESTORE))
            {
                error = LastError().empty() ? "restore plugin unavailable"
                    : LastError();
                return false;
            }
            if (rgba == nullptr || out == nullptr)
            {
                error = "invalid buffer";
                return false;
            }

            IvpRestoreConfig config{};
            config.struct_size = sizeof(config);
            config.enabled = 1;
            config.mode = mode;
            config.backend = IVP_BACKEND_AUTO;
            config.max_texture_mb = 0;
            config.debug_log = 0;

            IvpHostBuffer buffers[2];
            if (!FillRgbaBuffer(buffers[0], IVP_ROLE_INPUT, rgba, width, height) ||
                !FillRgbaBuffer(buffers[1], IVP_ROLE_OUTPUT, out, width, height))
            {
                error = "invalid dimensions";
                return false;
            }

            IvpInvokeCall call{};
            call.struct_size = sizeof(call);
            call.opcode = IVP_OP_RESTORE;
            call.config_kind = IVP_CONFIG_RESTORE;
            call.config_size = sizeof(config);
            call.config = &config;
            call.buffer_count = 2;
            call.buffers = buffers;

            IvpInvokeResult result{};
            result.struct_size = sizeof(result);
            return Invoke(state_, call, result, error);
        }

        bool ImagePluginClient::FormatConvert(const unsigned char* src,
            size_t srcBytes, int width, int height, uint32_t srcFormat,
            unsigned char* dst, size_t dstBytes, uint32_t dstFormat,
            std::string& error, uint32_t timeoutMs)
        {
            if (!Initialize() || !HasOp(IVP_OP_FORMAT_CONVERT))
            {
                error = LastError().empty()
                    ? "format convert plugin unavailable" : LastError();
                return false;
            }
            if (src == nullptr || dst == nullptr)
            {
                error = "invalid buffer";
                return false;
            }
            if (!IvpFormatDimOk(srcFormat, dstFormat, width, height))
            {
                error = "unsupported dimensions for this format";
                return false;
            }

            IvpFormatConvertConfig config{};
            config.struct_size = sizeof(config);
            config.src_format = static_cast<int32_t>(srcFormat);
            config.dst_format = static_cast<int32_t>(dstFormat);
            config.width = width;
            config.height = height;

            // Tight rows only: the plugin rejects a padded planar source and
            // callers hand in exactly-sized buffers.
            IvpHostBuffer buffers[2];
            if (!FillBuffer(buffers[0], IVP_ROLE_INPUT, src, nullptr, srcBytes,
                    width, height, srcFormat, 0) ||
                !FillBuffer(buffers[1], IVP_ROLE_OUTPUT, nullptr, dst, dstBytes,
                    width, height, dstFormat, 0))
            {
                error = "invalid buffer size";
                return false;
            }

            IvpInvokeCall call{};
            call.struct_size = sizeof(call);
            call.opcode = IVP_OP_FORMAT_CONVERT;
            call.config_kind = IVP_CONFIG_FORMAT_CONVERT;
            call.config_size = sizeof(config);
            call.config = &config;
            call.buffer_count = 2;
            call.buffers = buffers;
            call.timeout_ms = timeoutMs;

            IvpInvokeResult result{};
            result.struct_size = sizeof(result);
            if (!Invoke(state_, call, result, error))
            {
                // The plugin rejected this pair: it will keep rejecting it
                // until the sandbox respawns, so remember it. When the failure
                // was transport-level Invoke already dropped the host and
                // state_->host == nullptr, and no cache is written.
                if (state_ != nullptr && state_->host != nullptr)
                {
                    std::lock_guard<std::mutex> lock(state_->supportMutex);
                    state_->convertPairs[FormatPairKey(srcFormat, dstFormat)] = -1;
                }
                return false;
            }
            if (state_ != nullptr)
            {
                std::lock_guard<std::mutex> lock(state_->supportMutex);
                state_->convertPairs[FormatPairKey(srcFormat, dstFormat)] = 1;
            }
            return true;
        }

        bool ImagePluginClient::FormatConvertSupport(uint32_t srcFormat,
            uint32_t dstFormat, std::string* reason)
        {
            if (!IvpFormatConvertSupported(srcFormat, dstFormat))
            {
                if (reason != nullptr)
                    *reason = "format pair has no conversion shader";
                return false;
            }
            if (!Initialize() || !HasOp(IVP_OP_FORMAT_CONVERT))
            {
                if (reason != nullptr)
                    *reason = LastError().empty()
                        ? "format convert plugin unavailable" : LastError();
                return false;
            }
            if (state_ != nullptr)
            {
                std::lock_guard<std::mutex> lock(state_->supportMutex);
                std::map<uint64_t, int8_t>::const_iterator it =
                    state_->convertPairs.find(
                        FormatPairKey(srcFormat, dstFormat));
                if (it != state_->convertPairs.end() && it->second < 0)
                {
                    if (reason != nullptr)
                        *reason = "format pair failed earlier in this session";
                    return false;
                }
            }
            return true;
        }

        void ImagePluginClient::ResetScale() {}
        void ImagePluginClient::ResetRestore() {}

        unsigned char* ImagePluginClient::AllocateArena(size_t bytes)
        {
            if (!Initialize() || state_->host == nullptr || bytes == 0)
                return nullptr;
            return static_cast<unsigned char*>(
                ivp_host_arena_alloc(state_->host, bytes));
        }

        void ImagePluginClient::ReleaseArena(unsigned char* ptr)
        {
            if (state_ == nullptr || state_->host == nullptr || ptr == nullptr)
                return;
            ivp_host_arena_free(state_->host, ptr);
        }

        void ImagePluginClient::CancelCurrent()
        {
            if (state_ != nullptr && state_->host != nullptr)
                ivp_host_cancel_current(state_->host);
        }

        void ImagePluginClient::Shutdown()
        {
            if (state_ == nullptr)
                return;
            if (state_->host != nullptr)
            {
                ivp_host_shutdown(state_->host);
                ivp_host_destroy(state_->host);
                state_->host = nullptr;
            }
            state_->available = false;
            state_->capabilities = 0;
            state_->initialized = false;
        }

        ImagePluginClient& GetImagePluginClient()
        {
            static ImagePluginClient client;
            return client;
        }

    } // namespace Plugins
} // namespace Application
