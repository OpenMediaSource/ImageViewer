// Out-of-process plugin host runtime: implements host.h.
//
// One IvpHost owns one sandbox process (ivplugin-host) and one plugin instance.
// The process is spawned with its stdin/stdout bound to anonymous pipes; this
// file speaks the framed protocol from imageplugin/process.h and exposes the
// synchronous invoke API from imageplugin/host.h.
//
// Windows is the primary target; the POSIX branch is provided for Linux builds
// and uses fork/exec + pipes.

#include "imageplugin/host.h"
#include "imageplugin/process.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <signal.h>
#  include <sys/types.h>
#  include <sys/wait.h>
#  include <unistd.h>
extern char** environ;
#endif

namespace
{
    struct IvpIncoming
    {
        uint16_t type = 0;
        uint16_t flags = 0;
        uint32_t id = 0;
        std::vector<uint8_t> payload;
    };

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
} // namespace

struct IvpHost
{
    std::string helper;
    std::string plugin;
    std::string workdir;

    uint32_t maxPayload = IVP_DEFAULT_MAX_PAYLOAD;
    uint32_t invokeTimeoutMs = 30000;
    uint32_t connectTimeoutMs = 5000;

    IvpHostInfo info{};

#ifdef _WIN32
    HANDLE process = nullptr;
    HANDLE job = nullptr;
    HANDLE inWrite = nullptr;  // host -> child stdin
    HANDLE outRead = nullptr;  // child stdout -> host
#else
    pid_t pid = -1;
    int inWrite = -1;
    int outRead = -1;
#endif

    std::mutex writeMutex;
    std::mutex invokeMutex;
    std::mutex cvMutex;
    std::condition_variable cv;
    std::deque<IvpIncoming> incoming;
    bool broken = false;
    bool shutdownDone = false;
    bool readerStarted = false;
    std::thread reader;

    std::atomic<uint32_t> nextRequestId{ 1u };
    std::atomic<uint32_t> currentRequestId{ IVP_INVALID_ID };
};

namespace
{
    // ---------------------------------------------------------------------
    // Raw pipe I/O
    // ---------------------------------------------------------------------

#ifdef _WIN32
    bool WriteAll(HANDLE h, const void* data, size_t size)
    {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        while (size > 0)
        {
            DWORD written = 0;
            DWORD chunk = static_cast<DWORD>(size > 0x7FFFFFFFu
                ? 0x7FFFFFFFu : size);
            if (!WriteFile(h, p, chunk, &written, nullptr) || written == 0)
                return false;
            p += written;
            size -= written;
        }
        return true;
    }

    bool ReadAll(HANDLE h, void* data, size_t size)
    {
        uint8_t* p = static_cast<uint8_t*>(data);
        while (size > 0)
        {
            DWORD read = 0;
            DWORD chunk = static_cast<DWORD>(size > 0x7FFFFFFFu
                ? 0x7FFFFFFFu : size);
            if (!ReadFile(h, p, chunk, &read, nullptr) || read == 0)
                return false;
            p += read;
            size -= read;
        }
        return true;
    }
#else
    bool WriteAll(int fd, const void* data, size_t size)
    {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        while (size > 0)
        {
            ssize_t n = ::write(fd, p, size);
            if (n <= 0)
                return false;
            p += n;
            size -= static_cast<size_t>(n);
        }
        return true;
    }

    bool ReadAll(int fd, void* data, size_t size)
    {
        uint8_t* p = static_cast<uint8_t*>(data);
        while (size > 0)
        {
            ssize_t n = ::read(fd, p, size);
            if (n <= 0)
                return false;
            p += n;
            size -= static_cast<size_t>(n);
        }
        return true;
    }
#endif

    bool SendFrame(IvpHost* host, uint16_t type, uint32_t requestId,
        const void* payload, uint32_t payloadSize)
    {
        IvpFrameHeader header{};
        header.magic = IVP_FRAME_MAGIC;
        header.protocol_version = static_cast<uint16_t>(IVP_PROTOCOL_VERSION);
        header.header_size = static_cast<uint16_t>(sizeof(IvpFrameHeader));
        header.message_type = type;
        header.flags = 0;
        header.request_id = requestId;
        header.payload_size = payloadSize;

        std::lock_guard<std::mutex> lock(host->writeMutex);
#ifdef _WIN32
        if (!WriteAll(host->inWrite, &header, sizeof(header)))
            return false;
        if (payloadSize != 0 && !WriteAll(host->inWrite, payload, payloadSize))
            return false;
#else
        if (!WriteAll(host->inWrite, &header, sizeof(header)))
            return false;
        if (payloadSize != 0 && !WriteAll(host->inWrite, payload, payloadSize))
            return false;
#endif
        return true;
    }

    bool ReadFrame(IvpHost* host, IvpFrameHeader& header,
        std::vector<uint8_t>& payload)
    {
#ifdef _WIN32
        if (!ReadAll(host->outRead, &header, sizeof(header)))
            return false;
#else
        if (!ReadAll(host->outRead, &header, sizeof(header)))
            return false;
#endif
        if (header.magic != IVP_FRAME_MAGIC ||
            header.protocol_version != IVP_PROTOCOL_VERSION ||
            header.header_size != sizeof(IvpFrameHeader) ||
            header.payload_size > host->maxPayload)
            return false;
        payload.resize(header.payload_size);
        if (payload.size() != 0 &&
            !ReadAll(host->outRead, payload.data(), payload.size()))
            return false;
        return true;
    }

    void ReaderLoop(IvpHost* host)
    {
        for (;;)
        {
            IvpFrameHeader header{};
            std::vector<uint8_t> payload;
            if (!ReadFrame(host, header, payload))
                break;
            {
                std::lock_guard<std::mutex> lock(host->cvMutex);
                IvpIncoming msg;
                msg.type = header.message_type;
                msg.flags = header.flags;
                msg.id = header.request_id;
                msg.payload = std::move(payload);
                host->incoming.push_back(std::move(msg));
            }
            host->cv.notify_all();
        }
        {
            std::lock_guard<std::mutex> lock(host->cvMutex);
            host->broken = true;
        }
        host->cv.notify_all();
    }

    bool WaitMessage(IvpHost* host, uint32_t requestId, uint32_t timeoutMs,
        IvpIncoming& out, IvpStatus& status)
    {
        std::unique_lock<std::mutex> lock(host->cvMutex);
        const auto deadline = std::chrono::steady_clock::now() +
            std::chrono::milliseconds(timeoutMs);
        for (;;)
        {
            for (auto it = host->incoming.begin();
                it != host->incoming.end(); ++it)
            {
                if (it->id == requestId)
                {
                    out = std::move(*it);
                    host->incoming.erase(it);
                    return true;
                }
            }
            if (host->broken)
            {
                status = IVP_STATUS_IO_ERROR;
                return false;
            }
            if (host->cv.wait_until(lock, deadline) ==
                std::cv_status::timeout)
            {
                // Re-check once after waking up at the deadline.
                for (auto it = host->incoming.begin();
                    it != host->incoming.end(); ++it)
                {
                    if (it->id == requestId)
                    {
                        out = std::move(*it);
                        host->incoming.erase(it);
                        return true;
                    }
                }
                status = IVP_STATUS_TIMEOUT;
                return false;
            }
        }
    }

    // ---------------------------------------------------------------------
    // Process management
    // ---------------------------------------------------------------------

#ifdef _WIN32
    std::string QuoteArg(const std::string& value)
    {
        return "\"" + value + "\"";
    }

    bool SpawnProcess(IvpHost* host)
    {
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;

        HANDLE childStdinRead = nullptr;
        HANDLE parentStdinWrite = nullptr;
        HANDLE childStdoutWrite = nullptr;
        HANDLE parentStdoutRead = nullptr;
        if (!CreatePipe(&childStdinRead, &parentStdinWrite, &sa, 0))
            return false;
        if (!CreatePipe(&parentStdoutRead, &childStdoutWrite, &sa, 0))
        {
            CloseHandle(childStdinRead);
            CloseHandle(parentStdinWrite);
            return false;
        }
        SetHandleInformation(parentStdinWrite, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(parentStdoutRead, HANDLE_FLAG_INHERIT, 0);

        HANDLE nullOut = CreateFileA("NUL", GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);

        STARTUPINFOA si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = childStdinRead;
        si.hStdOutput = childStdoutWrite;
        si.hStdError = nullOut != INVALID_HANDLE_VALUE ? nullOut : childStdoutWrite;

        std::string command = QuoteArg(host->helper) +
            " --plugin " + QuoteArg(host->plugin);
        std::vector<char> commandLine(command.begin(), command.end());
        commandLine.push_back('\0');

        PROCESS_INFORMATION pi{};
        const char* cwd = host->workdir.empty() ? nullptr : host->workdir.c_str();
        BOOL ok = CreateProcessA(nullptr, commandLine.data(), nullptr, nullptr,
            TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, cwd, &si, &pi);
        if (!ok)
        {
            CloseHandle(childStdinRead);
            CloseHandle(parentStdinWrite);
            CloseHandle(parentStdoutRead);
            CloseHandle(childStdoutWrite);
            if (nullOut != INVALID_HANDLE_VALUE)
                CloseHandle(nullOut);
            return false;
        }

        HANDLE job = CreateJobObjectA(nullptr, nullptr);
        if (job != nullptr)
        {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags =
                JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(job, JobObjectExtendedLimitInformation,
                &info, sizeof(info));
            AssignProcessToJobObject(job, pi.hProcess);
        }

        CloseHandle(childStdinRead);
        CloseHandle(childStdoutWrite);
        if (nullOut != INVALID_HANDLE_VALUE)
            CloseHandle(nullOut);

        host->process = pi.hProcess;
        host->job = job;
        host->inWrite = parentStdinWrite;
        host->outRead = parentStdoutRead;
        ResumeThread(pi.hThread);
        CloseHandle(pi.hThread);
        return true;
    }

    void KillProcess(IvpHost* host, bool graceful)
    {
        if (host->process == nullptr)
            return;
        if (graceful)
        {
            if (WaitForSingleObject(host->process, 2000) == WAIT_TIMEOUT)
                TerminateProcess(host->process, 1);
        }
        else
        {
            TerminateProcess(host->process, 1);
        }
    }

    void CloseProcessHandles(IvpHost* host)
    {
        if (host->inWrite) { CloseHandle(host->inWrite); host->inWrite = nullptr; }
        if (host->outRead) { CloseHandle(host->outRead); host->outRead = nullptr; }
        if (host->process) { CloseHandle(host->process); host->process = nullptr; }
        if (host->job) { CloseHandle(host->job); host->job = nullptr; }
    }
#else
    bool SpawnProcess(IvpHost* host)
    {
        int inPipe[2] = { -1, -1 };
        int outPipe[2] = { -1, -1 };
        if (pipe(inPipe) != 0)
            return false;
        if (pipe(outPipe) != 0)
        {
            close(inPipe[0]); close(inPipe[1]);
            return false;
        }

        pid_t pid = fork();
        if (pid < 0)
        {
            close(inPipe[0]); close(inPipe[1]);
            close(outPipe[0]); close(outPipe[1]);
            return false;
        }
        if (pid == 0)
        {
            dup2(inPipe[0], STDIN_FILENO);
            dup2(outPipe[1], STDOUT_FILENO);
            int devnull = open("/dev/null", O_WRONLY);
            if (devnull >= 0)
                dup2(devnull, STDERR_FILENO);
            close(inPipe[0]); close(inPipe[1]);
            close(outPipe[0]); close(outPipe[1]);
            if (devnull >= 0)
                close(devnull);
            execl(host->helper.c_str(), host->helper.c_str(),
                "--plugin", host->plugin.c_str(), (char*)nullptr);
            _exit(127);
        }

        close(inPipe[0]);
        close(outPipe[1]);
        host->pid = pid;
        host->inWrite = inPipe[1];
        host->outRead = outPipe[0];
        return true;
    }

    void KillProcess(IvpHost* host, bool graceful)
    {
        if (host->pid <= 0)
            return;
        if (graceful)
        {
            for (int i = 0; i < 20; ++i)
            {
                int status = 0;
                pid_t r = waitpid(host->pid, &status, WNOHANG);
                if (r == host->pid)
                {
                    host->pid = -1;
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        kill(host->pid, SIGKILL);
        int status = 0;
        waitpid(host->pid, &status, 0);
        host->pid = -1;
    }

    void CloseProcessHandles(IvpHost* host)
    {
        if (host->inWrite >= 0) { close(host->inWrite); host->inWrite = -1; }
        if (host->outRead >= 0) { close(host->outRead); host->outRead = -1; }
    }
#endif

    void StopHost(IvpHost* host, bool graceful)
    {
        if (host->shutdownDone)
            return;
        host->shutdownDone = true;
        KillProcess(host, graceful);
        if (host->readerStarted && host->reader.joinable())
            host->reader.join();
        host->readerStarted = false;
        CloseProcessHandles(host);
    }
} // namespace

extern "C"
{

IvpStatus ivp_host_create(const IvpHostOptions* options, IvpHost** outHost)
{
    if (outHost == nullptr)
        return IVP_STATUS_INVALID_ARGUMENT;
    *outHost = nullptr;
    if (options == nullptr ||
        options->struct_size < sizeof(IvpHostOptions) ||
        options->plugin_path == nullptr)
        return IVP_STATUS_INVALID_ARGUMENT;

    IvpHost* host = new (std::nothrow) IvpHost();
    if (host == nullptr)
        return IVP_STATUS_OUT_OF_MEMORY;

    host->helper = options->helper_executable != nullptr
        ? options->helper_executable : "ivplugin-host";
    host->plugin = options->plugin_path;
    if (options->working_directory != nullptr)
        host->workdir = options->working_directory;
    if (options->connect_timeout_ms != 0)
        host->connectTimeoutMs = options->connect_timeout_ms;
    if (options->invoke_timeout_ms != 0)
        host->invokeTimeoutMs = options->invoke_timeout_ms;
    if (options->max_payload_bytes != 0)
        host->maxPayload = options->max_payload_bytes;

    if (!SpawnProcess(host))
    {
        delete host;
        return IVP_STATUS_IO_ERROR;
    }

    host->readerStarted = true;
    host->reader = std::thread(ReaderLoop, host);

    IvpHelloPayload hello{};
    hello.struct_size = sizeof(hello);
    hello.protocol_version = IVP_PROTOCOL_VERSION;
    hello.plugin_abi_version = IVP_PLUGIN_ABI_VERSION;
    hello.max_payload_bytes = host->maxPayload;
    hello.capabilities = 0;
    hello.flags = 0;
    CopyText(hello.host_name, sizeof(hello.host_name), "ImageViewer");

    if (!SendFrame(host, IVP_MSG_HELLO, 0, &hello, sizeof(hello)))
    {
        StopHost(host, false);
        delete host;
        return IVP_STATUS_IO_ERROR;
    }

    IvpIncoming reply;
    IvpStatus status = IVP_STATUS_OK;
    if (!WaitMessage(host, 0, host->connectTimeoutMs, reply, status))
    {
        StopHost(host, false);
        delete host;
        return status == IVP_STATUS_OK ? IVP_STATUS_TIMEOUT : status;
    }
    if (reply.type != IVP_MSG_HELLO_ACK ||
        reply.payload.size() < sizeof(IvpHelloAckPayload))
    {
        StopHost(host, false);
        delete host;
        return IVP_STATUS_PROTOCOL_ERROR;
    }

    IvpHelloAckPayload ack{};
    std::memcpy(&ack, reply.payload.data(), sizeof(ack));
    if (ack.protocol_version != IVP_PROTOCOL_VERSION)
    {
        StopHost(host, false);
        delete host;
        return IVP_STATUS_VERSION_MISMATCH;
    }

    host->info.struct_size = sizeof(IvpHostInfo);
    host->info.protocol_version = ack.protocol_version;
    host->info.plugin_abi_version = ack.plugin_abi_version;
    host->info.capabilities = ack.capabilities;
#ifdef _WIN32
    host->info.child_pid = GetProcessId(host->process);
#else
    host->info.child_pid = static_cast<uint32_t>(host->pid);
#endif
    host->info.reserved = 0;
    CopyText(host->info.plugin_name, sizeof(host->info.plugin_name), ack.plugin_name);
    CopyText(host->info.plugin_version, sizeof(host->info.plugin_version),
        ack.plugin_version);
    if (ack.max_payload_bytes != 0 && ack.max_payload_bytes < host->maxPayload)
        host->maxPayload = ack.max_payload_bytes;

    *outHost = host;
    return IVP_STATUS_OK;
}

IvpStatus ivp_host_info(IvpHost* host, IvpHostInfo* outInfo)
{
    if (host == nullptr || outInfo == nullptr ||
        outInfo->struct_size < sizeof(IvpHostInfo))
        return IVP_STATUS_INVALID_ARGUMENT;
    *outInfo = host->info;
    return IVP_STATUS_OK;
}

IvpStatus ivp_host_invoke(IvpHost* host, const IvpInvokeCall* call,
    IvpInvokeResult* outResult)
{
    if (host == nullptr || call == nullptr || outResult == nullptr ||
        call->struct_size < sizeof(IvpInvokeCall) ||
        outResult->struct_size < sizeof(IvpInvokeResult))
        return IVP_STATUS_INVALID_ARGUMENT;
    if (call->buffer_count > IVP_MAX_BUFFERS)
        return IVP_STATUS_INVALID_ARGUMENT;

    std::lock_guard<std::mutex> lock(host->invokeMutex);
    {
        std::lock_guard<std::mutex> cvLock(host->cvMutex);
        if (host->broken || host->shutdownDone)
            return IVP_STATUS_IO_ERROR;
    }

    const uint32_t bufferCount = call->buffer_count;
    const size_t baseSize = sizeof(IvpInvokePayload) +
        static_cast<size_t>(bufferCount) * sizeof(IvpBufferDesc);
    size_t configOffset = 0;
    size_t payloadSize = baseSize;
    if (call->config_size != 0)
    {
        payloadSize = Align8(payloadSize);
        configOffset = payloadSize;
        payloadSize += call->config_size;
    }

    std::vector<size_t> dataOffsets(bufferCount, 0);
    for (uint32_t i = 0; i < bufferCount; ++i)
    {
        payloadSize = Align8(payloadSize);
        dataOffsets[i] = payloadSize;
        const IvpHostBuffer& buffer = call->buffers[i];
        if (buffer.desc.size > host->maxPayload)
            return IVP_STATUS_INVALID_ARGUMENT;
        payloadSize += static_cast<size_t>(buffer.desc.size);
        if (payloadSize > host->maxPayload)
            return IVP_STATUS_INVALID_ARGUMENT;
    }

    std::vector<uint8_t> payload(payloadSize, 0);
    IvpInvokePayload* invoke = reinterpret_cast<IvpInvokePayload*>(payload.data());
    invoke->struct_size = sizeof(IvpInvokePayload);
    invoke->opcode = call->opcode;
    invoke->config_kind = call->config_kind;
    invoke->config_size = call->config_size;
    invoke->config_offset = configOffset;
    invoke->buffer_count = bufferCount;
    invoke->reserved = 0;

    if (call->config_size != 0)
    {
        if (call->config == nullptr)
            return IVP_STATUS_INVALID_ARGUMENT;
        std::memcpy(payload.data() + configOffset, call->config,
            call->config_size);
    }

    IvpBufferDesc* descs = reinterpret_cast<IvpBufferDesc*>(
        payload.data() + sizeof(IvpInvokePayload));
    for (uint32_t i = 0; i < bufferCount; ++i)
    {
        IvpHostBuffer& buffer = call->buffers[i];
        descs[i] = buffer.desc;
        descs[i].struct_size = sizeof(IvpBufferDesc);
        descs[i].offset = dataOffsets[i];
        if (buffer.desc.role == IVP_ROLE_INPUT && buffer.desc.size != 0)
        {
            if (buffer.input == nullptr)
                return IVP_STATUS_INVALID_ARGUMENT;
            std::memcpy(payload.data() + dataOffsets[i], buffer.input,
                static_cast<size_t>(buffer.desc.size));
        }
    }

    const uint32_t requestId = host->nextRequestId.fetch_add(1);
    host->currentRequestId.store(requestId);

    IvpStatus status = IVP_STATUS_OK;
    if (!SendFrame(host, IVP_MSG_INVOKE, requestId, payload.data(),
        static_cast<uint32_t>(payload.size())))
    {
        host->currentRequestId.store(IVP_INVALID_ID);
        return IVP_STATUS_IO_ERROR;
    }

    const uint32_t timeout = call->timeout_ms != 0
        ? call->timeout_ms : host->invokeTimeoutMs;
    IvpIncoming reply;
    if (!WaitMessage(host, requestId, timeout, reply, status))
    {
        host->currentRequestId.store(IVP_INVALID_ID);
        if (status == IVP_STATUS_TIMEOUT)
        {
            // The sandbox may still be stuck in the plugin; drop it so the next
            // call starts from a known state.
            StopHost(host, false);
        }
        return status;
    }
    host->currentRequestId.store(IVP_INVALID_ID);

    if (reply.type != IVP_MSG_RESULT ||
        reply.payload.size() < sizeof(IvpResultPayload))
        return IVP_STATUS_PROTOCOL_ERROR;

    IvpResultPayload result{};
    std::memcpy(&result, reply.payload.data(), sizeof(result));

    outResult->transport_status = IVP_STATUS_OK;
    outResult->plugin_status = result.status;
    outResult->request_id = requestId;
    CopyText(outResult->error_text, sizeof(outResult->error_text),
        result.error_text);

    const size_t descBytes = static_cast<size_t>(result.buffer_count) *
        sizeof(IvpBufferDesc);
    if (sizeof(IvpResultPayload) + descBytes > reply.payload.size())
        return IVP_STATUS_PROTOCOL_ERROR;

    const IvpBufferDesc* outDescs = reinterpret_cast<const IvpBufferDesc*>(
        reply.payload.data() + sizeof(IvpResultPayload));

    uint32_t outIndex = 0;
    for (uint32_t i = 0; i < bufferCount; ++i)
    {
        IvpHostBuffer& buffer = call->buffers[i];
        if (buffer.desc.role != IVP_ROLE_OUTPUT)
            continue;
        if (outIndex >= result.buffer_count)
            return IVP_STATUS_PROTOCOL_ERROR;
        const IvpBufferDesc& desc = outDescs[outIndex++];
        const uint64_t capacity = buffer.desc.size;
        uint64_t actual = desc.size;
        if (actual > capacity)
            actual = capacity;
        if (desc.offset > reply.payload.size() ||
            actual > reply.payload.size() - desc.offset)
            return IVP_STATUS_PROTOCOL_ERROR;
        if (buffer.output != nullptr && actual != 0)
            std::memcpy(buffer.output, reply.payload.data() + desc.offset,
                static_cast<size_t>(actual));
        buffer.desc.size = actual;
        if (desc.stride > 0)
            buffer.desc.stride = desc.stride;
    }

    return IVP_STATUS_OK;
}

IvpStatus ivp_host_cancel(IvpHost* host, uint32_t requestId)
{
    if (host == nullptr)
        return IVP_STATUS_INVALID_ARGUMENT;
    IvpCancelPayload cancel{};
    cancel.struct_size = sizeof(cancel);
    cancel.request_id = requestId;
    cancel.reason = 0;
    cancel.reserved = 0;
    return SendFrame(host, IVP_MSG_CANCEL, requestId, &cancel,
        sizeof(cancel)) ? IVP_STATUS_OK : IVP_STATUS_IO_ERROR;
}

IvpStatus ivp_host_cancel_current(IvpHost* host)
{
    if (host == nullptr)
        return IVP_STATUS_INVALID_ARGUMENT;
    const uint32_t current = host->currentRequestId.load();
    if (current == IVP_INVALID_ID)
        return IVP_STATUS_OK;
    return ivp_host_cancel(host, current);
}

IvpStatus ivp_host_shutdown(IvpHost* host)
{
    if (host == nullptr)
        return IVP_STATUS_INVALID_ARGUMENT;
    if (host->shutdownDone)
        return IVP_STATUS_OK;
    SendFrame(host, IVP_MSG_SHUTDOWN, 0, nullptr, 0);
    StopHost(host, true);
    return IVP_STATUS_OK;
}

void ivp_host_destroy(IvpHost* host)
{
    if (host == nullptr)
        return;
    if (!host->shutdownDone)
    {
        SendFrame(host, IVP_MSG_SHUTDOWN, 0, nullptr, 0);
        StopHost(host, true);
    }
    delete host;
}

} // extern "C"
