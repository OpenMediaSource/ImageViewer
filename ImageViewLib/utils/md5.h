#ifndef IV_UTILS_MD5_H
#define IV_UTILS_MD5_H

#include <atomic>
#include <cstddef>
#include <string>

// ============================================================================
// MD5 message digest (RFC 1321).
//
// Vendored public-domain implementation (Colin Plumb, 1993). It is only
// used for content comparison / duplicate detection — it is NOT suitable
// for security or cryptographic purposes.
//
// All methods are static and stateless (the streaming state lives in the
// caller-owned Context), so independent threads may hash concurrently.
// ============================================================================
namespace ImageUtils
{
    class MD5
    {
    public:
        static constexpr int DIGEST_LEN = 16;   // digest size in bytes

        /** Streaming state — treat as opaque, owned by the caller. */
        struct Context
        {
            unsigned int buf[4];    // digest state (a, b, c, d)
            unsigned int bytes[2];  // total bytes absorbed (64-bit, low first)
            unsigned int in[16];    // current 64-byte input block accumulator
        };

        /**
         * @brief Reset a context to start a new stream.
         */
        static void Init(Context* ctx);

        /**
         * @brief Absorb an arbitrary-length chunk into the stream.
         * @param data  Input bytes (may be nullptr only when len == 0).
         * @param len   Number of bytes; any chunk boundary is valid.
         */
        static void Update(Context* ctx, const void* data, size_t len);

        /**
         * @brief Finish the stream and write the 16-byte digest.
         *        The context is wiped and must be re-Init'ed for reuse.
         */
        static void Final(Context* ctx, unsigned char digest[DIGEST_LEN]);

        /**
         * @brief One-shot digest of a memory buffer (Init+Update+Final).
         */
        static void Digest(const void* data, size_t len,
                           unsigned char digest[DIGEST_LEN]);

        /**
         * @brief Lowercase 32-character hex representation of a digest.
         */
        static std::string ToHex(const unsigned char digest[DIGEST_LEN]);

        /**
         * @brief Stream a file through the hash in 1 MiB chunks
         *        (constant memory, regardless of file size).
         * @param path     File to hash.
         * @param digest   Receives the 16-byte digest on success.
         * @param progress Optional; receives 0..1 while hashing and 1.0 on
         *                 success. Only updated when hashing takes place.
         * @return true on success; false when the file cannot be opened
         *         or a read error occurs.
         */
        static bool DigestFile(const std::string& path,
                               unsigned char digest[DIGEST_LEN],
                               std::atomic<float>* progress = nullptr);
    };
} // namespace ImageUtils

#endif // IV_UTILS_MD5_H
