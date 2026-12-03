// Generic plugin sandbox: loads a plugin shared library and bridges the framed
// protocol from imageplugin/process.h to IvpPluginApi::invoke.
//
// Usage:
//   ivplugin-host --plugin <path-to-plugin-dll> [--log-level N]
//
// stdin/stdout are reserved for the protocol; logs go to stderr.

#include "imageplugin/plugin.h"
#include "imageplugin/process.h"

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
#  include <fcntl.h>
#  include <io.h>
#else
#  include <dlfcn.h>
#endif

namespace
{
    size_t Align8(size_t value)
    {
        return (value + 7u) & ~static_cast<size_t>(7u);
    }

    void CopyText(char* dst, size_t cap, const char* src)
    {
        if (cap == 0)
            return;
        if (!src)
            src = "";
        std::strncpy(dst, src, cap - 1);
        dst[cap - 1] = '\0';
    }

    bool ReadExact(void* data, size_t size)
    {
        return std::fread(data, 1, size, stdin) == size;
    }

    bool WriteExact(const void* data, size_t size)
    {
        if (size == 0)
            return true;
        return std::fwrite(data, 1, size, stdout) == size && std::fflush(stdout) == 0;
    }

    bool SendFrame(uint16_t type, uint32_t requestId, const void* payload,
        uint32_t payloadSize)
    {
        IvpFrameHeader header{};
        header.magic = IVP_FRAME_MAGIC;
        header.protocol_version = static_cast<uint16_t>(IVP_PROTOCOL_VERSION);
        header.header_size = static_cast<uint16_t>(sizeof(IvpFrameHeader));
        header.message_type = type;
        header.flags = 0;
        header.request_id = requestId;
        header.payload_size = payloadSize;
        return WriteExact(&header, sizeof(header)) &&
            WriteExact(payload, payloadSize);
    }

    void SendError(uint32_t requestId, IvpStatus status, const char* text)
    {
        IvpResultPayload result{};
        result.struct_size = sizeof(result);
        result.status = static_cast<uint32_t>(status);
        result.buffer_count = 0;
        result.reserved = 0;
        CopyText(result.error_text, sizeof(result.error_text), text);
        SendFrame(IVP_MSG_RESULT, requestId, &result, sizeof(result));
    }

    typedef const IvpPluginApi* (*GetApiFn)(uint32_t);

    struct Library
    {
#ifdef _WIN32
        HMODULE handle = nullptr;
#else
        void* handle = nullptr;
#endif
        GetApiFn getApi = nullptr;

        bool Load(const std::string& path)
        {
#ifdef _WIN32
            handle = LoadLibraryA(path.c_str());
            if (handle == nullptr)
                return false;
            getApi = reinterpret_cast<GetApiFn>(
                GetProcAddress(handle, "ivPluginGetApiV2"));
#else
            handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (handle == nullptr)
                return false;
            getApi = reinterpret_cast<GetApiFn>(dlsym(handle, "ivPluginGetApiV2"));
#endif
            return getApi != nullptr;
        }

        void Unload()
        {
#ifdef _WIN32
            if (handle != nullptr)
                FreeLibrary(handle);
#else
            if (handle != nullptr)
                dlclose(handle);
#endif
            handle = nullptr;
            getApi = nullptr;
        }
    };

    bool HandleInvoke(const IvpPluginApi* api, void* instance,
        const IvpFrameHeader& header, const std::vector<uint8_t>& payload)
    {
        if (payload.size() < sizeof(IvpInvokePayload))
        {
            SendError(header.request_id, IVP_STATUS_PROTOCOL_ERROR,
                "truncated invoke payload");
            return true;
        }

        IvpInvokePayload invoke{};
        std::memcpy(&invoke, payload.data(), sizeof(invoke));
        if (invoke.buffer_count > IVP_MAX_BUFFERS)
        {
            SendError(header.request_id, IVP_STATUS_PROTOCOL_ERROR,
                "too many buffers");
            return true;
        }

        const size_t descBytes = static_cast<size_t>(invoke.buffer_count) *
            sizeof(IvpBufferDesc);
        if (sizeof(IvpInvokePayload) + descBytes > payload.size())
        {
            SendError(header.request_id, IVP_STATUS_PROTOCOL_ERROR,
                "descriptor region out of bounds");
            return true;
        }

        if (invoke.config_size != 0 &&
            (invoke.config_offset > payload.size() ||
             invoke.config_size > payload.size() - invoke.config_offset))
        {
            SendError(header.request_id, IVP_STATUS_PROTOCOL_ERROR,
                "config region out of bounds");
            return true;
        }

        const IvpBufferDesc* descs = reinterpret_cast<const IvpBufferDesc*>(
            payload.data() + sizeof(IvpInvokePayload));
        std::vector<IvpBuffer> buffers(invoke.buffer_count);
        std::vector<uint64_t> capacities(invoke.buffer_count, 0);
        for (uint32_t i = 0; i < invoke.buffer_count; ++i)
        {
            const IvpBufferDesc& desc = descs[i];
            if (desc.offset > payload.size() ||
                desc.size > payload.size() - desc.offset)
            {
                SendError(header.request_id, IVP_STATUS_PROTOCOL_ERROR,
                    "buffer region out of bounds");
                return true;
            }
            buffers[i].desc = desc;
            buffers[i].data = const_cast<uint8_t*>(payload.data() + desc.offset);
            capacities[i] = desc.size;
        }

        IvpInvokeRequest request{};
        request.struct_size = sizeof(request);
        request.opcode = invoke.opcode;
        request.config.kind = invoke.config_kind;
        request.config.size = invoke.config_size;
        request.config.data = invoke.config_size != 0
            ? payload.data() + invoke.config_offset : nullptr;
        request.buffer_count = invoke.buffer_count;
        request.reserved = 0;
        request.buffers = buffers.data();
        request.request_id = header.request_id;
        request.timeout_ms = 0;

        IvpInvokeResponse response{};
        response.struct_size = sizeof(response);
        response.status = IVP_STATUS_OK;
        response.buffer_count = invoke.buffer_count;
        response.reserved = 0;
        response.buffers = buffers.data();
        response.error_text[0] = '\0';

        IvpStatus status = api->invoke(instance, &request, &response);
        if (status != IVP_STATUS_OK && response.status == IVP_STATUS_OK)
            response.status = status;

        uint32_t outCount = 0;
        for (uint32_t i = 0; i < invoke.buffer_count; ++i)
        {
            if (buffers[i].desc.role == IVP_ROLE_OUTPUT)
                ++outCount;
        }

        size_t resultSize = sizeof(IvpResultPayload) +
            static_cast<size_t>(outCount) * sizeof(IvpBufferDesc);
        std::vector<size_t> offsets(outCount, 0);
        uint32_t outIndex = 0;
        for (uint32_t i = 0; i < invoke.buffer_count; ++i)
        {
            if (buffers[i].desc.role != IVP_ROLE_OUTPUT)
                continue;
            resultSize = Align8(resultSize);
            offsets[outIndex++] = resultSize;
            uint64_t size = buffers[i].desc.size;
            if (size > capacities[i])
                size = capacities[i];
            resultSize += static_cast<size_t>(size);
        }

        std::vector<uint8_t> result(resultSize, 0);
        IvpResultPayload* resultHeader =
            reinterpret_cast<IvpResultPayload*>(result.data());
        resultHeader->struct_size = sizeof(IvpResultPayload);
        resultHeader->status = response.status;
        resultHeader->buffer_count = outCount;
        resultHeader->reserved = 0;
        CopyText(resultHeader->error_text, sizeof(resultHeader->error_text),
            response.error_text);

        IvpBufferDesc* outDescs = reinterpret_cast<IvpBufferDesc*>(
            result.data() + sizeof(IvpResultPayload));
        outIndex = 0;
        for (uint32_t i = 0; i < invoke.buffer_count; ++i)
        {
            if (buffers[i].desc.role != IVP_ROLE_OUTPUT)
                continue;
            uint64_t size = buffers[i].desc.size;
            if (size > capacities[i])
                size = capacities[i];
            outDescs[outIndex] = buffers[i].desc;
            outDescs[outIndex].struct_size = sizeof(IvpBufferDesc);
            outDescs[outIndex].offset = offsets[outIndex];
            outDescs[outIndex].size = size;
            if (size != 0 && buffers[i].data != nullptr)
                std::memcpy(result.data() + offsets[outIndex], buffers[i].data,
                    static_cast<size_t>(size));
            ++outIndex;
        }

        SendFrame(IVP_MSG_RESULT, header.request_id, result.data(),
            static_cast<uint32_t>(result.size()));
        return true;
    }
} // namespace

int main(int argc, char** argv)
{
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    std::string pluginPath;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--plugin") == 0 && i + 1 < argc)
            pluginPath = argv[++i];
    }
    if (pluginPath.empty())
    {
        std::fprintf(stderr, "ivplugin-host: --plugin <path> is required\n");
        return 2;
    }

    Library library;
    if (!library.Load(pluginPath))
    {
        std::fprintf(stderr, "ivplugin-host: cannot load plugin %s\n",
            pluginPath.c_str());
        return 3;
    }

    const IvpPluginApi* api = library.getApi(IVP_PLUGIN_ABI_VERSION);
    if (api == nullptr || api->struct_size < sizeof(IvpPluginApi) ||
        api->abi_version != IVP_PLUGIN_ABI_VERSION)
    {
        std::fprintf(stderr, "ivplugin-host: plugin ABI mismatch\n");
        library.Unload();
        return 4;
    }

    IvpFrameHeader header{};
    std::vector<uint8_t> payload;
    if (!ReadExact(&header, sizeof(header)) ||
        header.magic != IVP_FRAME_MAGIC ||
        header.protocol_version != IVP_PROTOCOL_VERSION ||
        header.header_size != sizeof(IvpFrameHeader) ||
        header.message_type != IVP_MSG_HELLO ||
        header.payload_size < sizeof(IvpHelloPayload))
    {
        std::fprintf(stderr, "ivplugin-host: bad HELLO\n");
        library.Unload();
        return 5;
    }
    payload.resize(header.payload_size);
    if (!ReadExact(payload.data(), payload.size()))
    {
        library.Unload();
        return 5;
    }

    IvpHelloPayload hello{};
    std::memcpy(&hello, payload.data(), sizeof(hello));
    uint32_t maxPayload = hello.max_payload_bytes != 0
        ? hello.max_payload_bytes : IVP_DEFAULT_MAX_PAYLOAD;

    const IvpPluginInfo* info = api->info != nullptr ? api->info() : nullptr;
    IvpHelloAckPayload ack{};
    ack.struct_size = sizeof(ack);
    ack.protocol_version = IVP_PROTOCOL_VERSION;
    ack.plugin_abi_version = IVP_PLUGIN_ABI_VERSION;
    ack.max_payload_bytes = maxPayload;
    ack.capabilities = info != nullptr ? info->capabilities : 0;
    ack.flags = 0;
    CopyText(ack.plugin_name, sizeof(ack.plugin_name),
        info != nullptr ? info->name : "unknown");
    CopyText(ack.plugin_version, sizeof(ack.plugin_version),
        info != nullptr ? info->version : "");
    if (!SendFrame(IVP_MSG_HELLO_ACK, 0, &ack, sizeof(ack)))
    {
        library.Unload();
        return 6;
    }

    void* instance = nullptr;
    if (api->create != nullptr)
    {
        if (api->create(&instance) != IVP_STATUS_OK)
        {
            std::fprintf(stderr, "ivplugin-host: create failed\n");
            library.Unload();
            return 7;
        }
    }

    bool running = true;
    while (running)
    {
        IvpFrameHeader frame{};
        if (!ReadExact(&frame, sizeof(frame)))
            break;
        if (frame.magic != IVP_FRAME_MAGIC ||
            frame.protocol_version != IVP_PROTOCOL_VERSION ||
            frame.header_size != sizeof(IvpFrameHeader) ||
            frame.payload_size > maxPayload)
        {
            SendError(frame.request_id, IVP_STATUS_PROTOCOL_ERROR,
                "invalid frame");
            break;
        }

        std::vector<uint8_t> body(frame.payload_size);
        if (body.size() != 0 && !ReadExact(body.data(), body.size()))
            break;

        switch (frame.message_type)
        {
        case IVP_MSG_INVOKE:
            HandleInvoke(api, instance, frame, body);
            break;
        case IVP_MSG_PING:
            SendFrame(IVP_MSG_PONG, frame.request_id, nullptr, 0);
            break;
        case IVP_MSG_CANCEL:
            if (api->cancel != nullptr && body.size() >= sizeof(IvpCancelPayload))
            {
                IvpCancelPayload cancel{};
                std::memcpy(&cancel, body.data(), sizeof(cancel));
                api->cancel(instance, cancel.request_id);
            }
            break;
        case IVP_MSG_SHUTDOWN:
            running = false;
            break;
        default:
            SendError(frame.request_id, IVP_STATUS_PROTOCOL_ERROR,
                "unsupported message");
            break;
        }
    }

    if (api->destroy != nullptr)
        api->destroy(instance);
    library.Unload();
    return 0;
}
