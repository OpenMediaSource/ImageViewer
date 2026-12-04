#ifndef IMAGEVIEW_PLUGIN_CLIENT_H
#define IMAGEVIEW_PLUGIN_CLIENT_H

// High-level client for the out-of-process image plugin.
//
// The UI and the image jobs use this instead of the former in-process
// ImageGL:: calls. It discovers the sandbox + plugin DLL, spawns the sandbox
// lazily on first use and maps the app's RGBA8 buffers to the wire protocol.
//
// Threading: invokes are serialized internally; CancelCurrent() may be called
// from another thread while an invoke is blocked.

#include <cstdint>
#include <string>

namespace Application
{
    namespace Plugins
    {
        struct ImagePluginClientState;

        struct ScaleParams
        {
            std::string preset = "hq-a";
            bool allowApproximate = true;
            int maxTextureMb = 0;
        };

        class ImagePluginClient
        {
        public:
            bool Initialize();
            bool Available() const;
            bool HasOp(uint32_t opcode) const;
            uint32_t Capabilities() const;
            const std::string& LastError() const;

            bool Scale(const unsigned char* rgba, int width, int height,
                unsigned char* out, int dstWidth, int dstHeight,
                const ScaleParams& params, std::string& error);

            bool Restore(const unsigned char* rgba, int width, int height,
                unsigned char* out, int mode, std::string& error);

            // GPU format conversion (IVP_OP_FORMAT_CONVERT). `srcFormat` and
            // `dstFormat` are IVP_FORMAT_* values; `srcBytes` / `dstBytes` are
            // the tight byte counts of the two buffers, i.e. what the plugin
            // uses as its input size and output capacity. Both buffers must be
            // tightly packed (stride == 0); pass an arena pointer as `dst` to
            // let the plugin write the result in place. A 4:2:0 source with a
            // padded stride is rejected by the plugin, so callers must compact
            // first. `timeoutMs` of 0 uses the host's 120s default; a shorter
            // value is worth it for the first call, because a failure destroys
            // the host and the next call respawns the sandbox.
            bool FormatConvert(const unsigned char* src, size_t srcBytes,
                int width, int height, uint32_t srcFormat,
                unsigned char* dst, size_t dstBytes, uint32_t dstFormat,
                std::string& error, uint32_t timeoutMs = 0);

            // Cheap pre-flight for FormatConvert: the static src/dst rule plus
            // a cache of pairs this sandbox has already failed (so a batch does
            // not pay the sandbox round trip for every file). When this returns
            // false the caller must convert on the CPU instead.
            bool FormatConvertSupport(uint32_t srcFormat, uint32_t dstFormat,
                std::string* reason = nullptr);

            // Pixel scratch that lives in the sandbox's shared arena. A buffer
            // returned here can be filled in place by the app and then passed as
            // Scale/Restore's `out`: the sandbox reads and writes that memory
            // directly, so the pixels never touch a pipe or a staging copy.
            //
            // Returns nullptr when the arena is unavailable (sandbox too old,
            // Linux build, IMAGEVIEWER_PLUGIN_ARENA_MB=0); the caller must then
            // fall back to ordinary memory. Release exactly once - the arena is
            // only rewound when every outstanding block is gone.
            unsigned char* AllocateArena(size_t bytes);
            void ReleaseArena(unsigned char* ptr);

            // No-ops kept for parity with the old ImageGL reset calls.
            void ResetScale();
            void ResetRestore();

            void CancelCurrent();
            void Shutdown();

        private:
            ImagePluginClientState* state_ = nullptr;
        };

        ImagePluginClient& GetImagePluginClient();

    } // namespace Plugins
} // namespace Application

#endif // IMAGEVIEW_PLUGIN_CLIENT_H
