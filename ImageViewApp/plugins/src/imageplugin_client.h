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
