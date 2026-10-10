// MD5 message-digest algorithm (RFC 1321).
//
// The algorithm is due to Ron Rivest. The original public-domain reference
// implementation was written by Colin Plumb in 1993; no copyright is claimed.
// Adapted for this project: C++/namespace wrapping, 64-bit-safe length
// accounting in Update(), and a streaming DigestFile() helper.
//
// NOTE: MD5 is used for content comparison only — NOT for security.

#include "md5.h"

#include <cstdio>
#include <cstring>
#include <vector>

// Big-endian detection. MSVC targets are always little-endian; GCC/Clang
// expose __BYTE_ORDER__. MD5 is defined on little-endian words, so on
// big-endian hosts every input block (and the final state) must be swapped.
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define IV_MD5_BIG_ENDIAN 1
#endif

// The four core functions - F1 is optimized somewhat.
#define IV_MD5_F1(x, y, z) (z ^ (x & (y ^ z)))
#define IV_MD5_F2(x, y, z) IV_MD5_F1(z, x, y)
#define IV_MD5_F3(x, y, z) (x ^ y ^ z)
#define IV_MD5_F4(x, y, z) (y ^ (x | ~z))

// The central step of the MD5 algorithm.
#define IV_MD5_STEP(f, w, x, y, z, data, s) \
    (w += f(x, y, z) + (data), w = (w << (s)) | (w >> (32 - (s))), w += x)

namespace ImageUtils
{
    namespace
    {
        // Swap the byte order of `words` 32-bit words (no-op on LE hosts).
        void ByteReverse(unsigned int* buf, size_t words)
        {
#ifdef IV_MD5_BIG_ENDIAN
            for (size_t i = 0; i < words; ++i)
            {
                const unsigned int w = buf[i];
                buf[i] = ((w >> 24) & 0x000000ffu) | ((w >> 8) & 0x0000ff00u) |
                         ((w << 8) & 0x00ff0000u) | ((w << 24) & 0xff000000u);
            }
#else
            (void)buf;
            (void)words;
#endif
        }

        // The core MD5 transform: one 64-byte block, in-place state update.
        void Transform(unsigned int buf[4], const unsigned int in[16])
        {
            unsigned int a = buf[0], b = buf[1], c = buf[2], d = buf[3];

            IV_MD5_STEP(IV_MD5_F1, a, b, c, d, in[0] + 0xd76aa478u, 7);
            IV_MD5_STEP(IV_MD5_F1, d, a, b, c, in[1] + 0xe8c7b756u, 12);
            IV_MD5_STEP(IV_MD5_F1, c, d, a, b, in[2] + 0x242070dbu, 17);
            IV_MD5_STEP(IV_MD5_F1, b, c, d, a, in[3] + 0xc1bdceeeu, 22);
            IV_MD5_STEP(IV_MD5_F1, a, b, c, d, in[4] + 0xf57c0fafu, 7);
            IV_MD5_STEP(IV_MD5_F1, d, a, b, c, in[5] + 0x4787c62au, 12);
            IV_MD5_STEP(IV_MD5_F1, c, d, a, b, in[6] + 0xa8304613u, 17);
            IV_MD5_STEP(IV_MD5_F1, b, c, d, a, in[7] + 0xfd469501u, 22);
            IV_MD5_STEP(IV_MD5_F1, a, b, c, d, in[8] + 0x698098d8u, 7);
            IV_MD5_STEP(IV_MD5_F1, d, a, b, c, in[9] + 0x8b44f7afu, 12);
            IV_MD5_STEP(IV_MD5_F1, c, d, a, b, in[10] + 0xffff5bb1u, 17);
            IV_MD5_STEP(IV_MD5_F1, b, c, d, a, in[11] + 0x895cd7beu, 22);
            IV_MD5_STEP(IV_MD5_F1, a, b, c, d, in[12] + 0x6b901122u, 7);
            IV_MD5_STEP(IV_MD5_F1, d, a, b, c, in[13] + 0xfd987193u, 12);
            IV_MD5_STEP(IV_MD5_F1, c, d, a, b, in[14] + 0xa679438eu, 17);
            IV_MD5_STEP(IV_MD5_F1, b, c, d, a, in[15] + 0x49b40821u, 22);

            IV_MD5_STEP(IV_MD5_F2, a, b, c, d, in[1] + 0xf61e2562u, 5);
            IV_MD5_STEP(IV_MD5_F2, d, a, b, c, in[6] + 0xc040b340u, 9);
            IV_MD5_STEP(IV_MD5_F2, c, d, a, b, in[11] + 0x265e5a51u, 14);
            IV_MD5_STEP(IV_MD5_F2, b, c, d, a, in[0] + 0xe9b6c7aau, 20);
            IV_MD5_STEP(IV_MD5_F2, a, b, c, d, in[5] + 0xd62f105du, 5);
            IV_MD5_STEP(IV_MD5_F2, d, a, b, c, in[10] + 0x02441453u, 9);
            IV_MD5_STEP(IV_MD5_F2, c, d, a, b, in[15] + 0xd8a1e681u, 14);
            IV_MD5_STEP(IV_MD5_F2, b, c, d, a, in[4] + 0xe7d3fbc8u, 20);
            IV_MD5_STEP(IV_MD5_F2, a, b, c, d, in[9] + 0x21e1cde6u, 5);
            IV_MD5_STEP(IV_MD5_F2, d, a, b, c, in[14] + 0xc33707d6u, 9);
            IV_MD5_STEP(IV_MD5_F2, c, d, a, b, in[3] + 0xf4d50d87u, 14);
            IV_MD5_STEP(IV_MD5_F2, b, c, d, a, in[8] + 0x455a14edu, 20);
            IV_MD5_STEP(IV_MD5_F2, a, b, c, d, in[13] + 0xa9e3e905u, 5);
            IV_MD5_STEP(IV_MD5_F2, d, a, b, c, in[2] + 0xfcefa3f8u, 9);
            IV_MD5_STEP(IV_MD5_F2, c, d, a, b, in[7] + 0x676f02d9u, 14);
            IV_MD5_STEP(IV_MD5_F2, b, c, d, a, in[12] + 0x8d2a4c8au, 20);

            IV_MD5_STEP(IV_MD5_F3, a, b, c, d, in[5] + 0xfffa3942u, 4);
            IV_MD5_STEP(IV_MD5_F3, d, a, b, c, in[8] + 0x8771f681u, 11);
            IV_MD5_STEP(IV_MD5_F3, c, d, a, b, in[11] + 0x6d9d6122u, 16);
            IV_MD5_STEP(IV_MD5_F3, b, c, d, a, in[14] + 0xfde5380cu, 23);
            IV_MD5_STEP(IV_MD5_F3, a, b, c, d, in[1] + 0xa4beea44u, 4);
            IV_MD5_STEP(IV_MD5_F3, d, a, b, c, in[4] + 0x4bdecfa9u, 11);
            IV_MD5_STEP(IV_MD5_F3, c, d, a, b, in[7] + 0xf6bb4b60u, 16);
            IV_MD5_STEP(IV_MD5_F3, b, c, d, a, in[10] + 0xbebfbc70u, 23);
            IV_MD5_STEP(IV_MD5_F3, a, b, c, d, in[13] + 0x289b7ec6u, 4);
            IV_MD5_STEP(IV_MD5_F3, d, a, b, c, in[0] + 0xeaa127fau, 11);
            IV_MD5_STEP(IV_MD5_F3, c, d, a, b, in[3] + 0xd4ef3085u, 16);
            IV_MD5_STEP(IV_MD5_F3, b, c, d, a, in[6] + 0x04881d05u, 23);
            IV_MD5_STEP(IV_MD5_F3, a, b, c, d, in[9] + 0xd9d4d039u, 4);
            IV_MD5_STEP(IV_MD5_F3, d, a, b, c, in[12] + 0xe6db99e5u, 11);
            IV_MD5_STEP(IV_MD5_F3, c, d, a, b, in[15] + 0x1fa27cf8u, 16);
            IV_MD5_STEP(IV_MD5_F3, b, c, d, a, in[2] + 0xc4ac5665u, 23);

            IV_MD5_STEP(IV_MD5_F4, a, b, c, d, in[0] + 0xf4292244u, 6);
            IV_MD5_STEP(IV_MD5_F4, d, a, b, c, in[7] + 0x432aff97u, 10);
            IV_MD5_STEP(IV_MD5_F4, c, d, a, b, in[14] + 0xab9423a7u, 15);
            IV_MD5_STEP(IV_MD5_F4, b, c, d, a, in[5] + 0xfc93a039u, 21);
            IV_MD5_STEP(IV_MD5_F4, a, b, c, d, in[12] + 0x655b59c3u, 6);
            IV_MD5_STEP(IV_MD5_F4, d, a, b, c, in[3] + 0x8f0ccc92u, 10);
            IV_MD5_STEP(IV_MD5_F4, c, d, a, b, in[10] + 0xffeff47du, 15);
            IV_MD5_STEP(IV_MD5_F4, b, c, d, a, in[1] + 0x85845dd1u, 21);
            IV_MD5_STEP(IV_MD5_F4, a, b, c, d, in[8] + 0x6fa87e4fu, 6);
            IV_MD5_STEP(IV_MD5_F4, d, a, b, c, in[15] + 0xfe2ce6e0u, 10);
            IV_MD5_STEP(IV_MD5_F4, c, d, a, b, in[6] + 0xa3014314u, 15);
            IV_MD5_STEP(IV_MD5_F4, b, c, d, a, in[13] + 0x4e0811a1u, 21);
            IV_MD5_STEP(IV_MD5_F4, a, b, c, d, in[4] + 0xf7537e82u, 6);
            IV_MD5_STEP(IV_MD5_F4, d, a, b, c, in[11] + 0xbd3af235u, 10);
            IV_MD5_STEP(IV_MD5_F4, c, d, a, b, in[2] + 0x2ad7d2bbu, 15);
            IV_MD5_STEP(IV_MD5_F4, b, c, d, a, in[9] + 0xeb86d391u, 21);

            buf[0] += a;
            buf[1] += b;
            buf[2] += c;
            buf[3] += d;
        }
    } // anonymous namespace

    void MD5::Init(Context* ctx)
    {
        if (ctx == nullptr)
            return;
        ctx->buf[0] = 0x67452301u;
        ctx->buf[1] = 0xefcdab89u;
        ctx->buf[2] = 0x98badcfeu;
        ctx->buf[3] = 0x10325476u;
        ctx->bytes[0] = 0;
        ctx->bytes[1] = 0;
    }

    void MD5::Update(Context* ctx, const void* data, size_t len)
    {
        if (ctx == nullptr || len == 0)
            return;

        // Total bytes absorbed so far, as a 64-bit counter split into two
        // 32-bit words (low first — Final() depends on this layout).
        const unsigned long long prev =
            (((unsigned long long)ctx->bytes[1] << 32) | ctx->bytes[0]);
        const unsigned long long total = prev + (unsigned long long)len;
        ctx->bytes[0] = (unsigned int)total;
        ctx->bytes[1] = (unsigned int)(total >> 32);

        const unsigned char* buf = (const unsigned char*)data;

        // Top up a partially-filled block first, if any.
        const size_t have = (size_t)(prev & 0x3fu);
        if (have != 0)
        {
            const size_t space = 64u - have;
            const size_t fill = (len < space) ? len : space;
            std::memcpy((unsigned char*)ctx->in + have, buf, fill);
            buf += fill;
            len -= fill;
            if (fill < space)           // block still incomplete
                return;
            ByteReverse(ctx->in, 16);
            Transform(ctx->buf, ctx->in);
        }

        // Whole blocks straight from the caller's buffer.
        while (len >= 64)
        {
            std::memcpy(ctx->in, buf, 64);
            ByteReverse(ctx->in, 16);
            Transform(ctx->buf, ctx->in);
            buf += 64;
            len -= 64;
        }

        // Keep the tail for the next call / Final().
        std::memcpy(ctx->in, buf, len);
    }

    void MD5::Final(Context* ctx, unsigned char digest[DIGEST_LEN])
    {
        if (ctx == nullptr)
            return;

        unsigned char* const in = (unsigned char*)ctx->in;
        const size_t used = (size_t)(ctx->bytes[0] & 0x3fu);   // bytes buffered

        in[used] = 0x80u;                    // first padding byte (always room)

        if (used < 56u)
        {
            std::memset(in + used + 1u, 0, 56u - used - 1u);
        }
        else
        {
            // Padding spills past the length field: finish this block,
            // then start a fresh one containing only padding + length.
            std::memset(in + used + 1u, 0, 64u - used - 1u);
            ByteReverse(ctx->in, 16);
            Transform(ctx->buf, ctx->in);
            std::memset(in, 0, 56u);
        }

        // 64-bit message length in bits (low word first).
        ctx->in[14] = ctx->bytes[0] << 3;
        ctx->in[15] = (ctx->bytes[1] << 3) | (ctx->bytes[0] >> 29);
        ByteReverse(ctx->in, 14);            // message+padding words only

        Transform(ctx->buf, ctx->in);
        ByteReverse((unsigned int*)ctx->buf, 4);

        if (digest != nullptr)
            std::memcpy(digest, ctx->buf, (size_t)DIGEST_LEN);
        std::memset(ctx, 0, sizeof(*ctx));   // wipe the state
    }

    void MD5::Digest(const void* data, size_t len, unsigned char digest[DIGEST_LEN])
    {
        Context ctx;
        Init(&ctx);
        if (data != nullptr && len > 0)
            Update(&ctx, data, len);
        Final(&ctx, digest);
    }

    std::string MD5::ToHex(const unsigned char digest[DIGEST_LEN])
    {
        static const char kHex[] = "0123456789abcdef";
        std::string out;
        out.reserve((size_t)DIGEST_LEN * 2u);
        for (int i = 0; i < DIGEST_LEN; ++i)
        {
            out.push_back(kHex[(digest[i] >> 4) & 0x0f]);
            out.push_back(kHex[digest[i] & 0x0f]);
        }
        return out;
    }

    bool MD5::DigestFile(const std::string& path, unsigned char digest[DIGEST_LEN],
                         std::atomic<float>* progress)
    {
        if (progress != nullptr)
            progress->store(0.0f);

        std::FILE* f = std::fopen(path.c_str(), "rb");
        if (f == nullptr)
            return false;

        // 64-bit-safe file size; rewinds to 0 afterwards (mirrors the
        // helper in process/imagecompare.cpp).
        long long size = 0;
#ifdef _WIN32
        if (_fseeki64(f, 0, SEEK_END) != 0)
        {
            std::fclose(f);
            return false;
        }
        size = _ftelli64(f);
        if (size < 0 || _fseeki64(f, 0, SEEK_SET) != 0)
        {
            std::fclose(f);
            return false;
        }
#else
        if (fseeko(f, 0, SEEK_END) != 0)
        {
            std::fclose(f);
            return false;
        }
        size = (long long)ftello(f);
        if (size < 0 || fseeko(f, 0, SEEK_SET) != 0)
        {
            std::fclose(f);
            return false;
        }
#endif

        Context ctx;
        Init(&ctx);

        static const size_t kChunk = 1024u * 1024u;   // 1 MiB
        std::vector<unsigned char> buf(kChunk);

        long long done = 0;
        while (done < size)
        {
            const long long remaining = size - done;
            const size_t want =
                (remaining < (long long)kChunk) ? (size_t)remaining : kChunk;
            if (std::fread(buf.data(), 1, want, f) != want)
            {
                std::fclose(f);
                return false;
            }
            Update(&ctx, buf.data(), want);
            done += (long long)want;
            if (progress != nullptr && size > 0)
                progress->store((float)((double)done / (double)size));
        }

        std::fclose(f);
        Final(&ctx, digest);
        if (progress != nullptr)
            progress->store(1.0f);
        return true;
    }

} // namespace ImageUtils

#undef IV_MD5_F1
#undef IV_MD5_F2
#undef IV_MD5_F3
#undef IV_MD5_F4
#undef IV_MD5_STEP
#ifdef IV_MD5_BIG_ENDIAN
#undef IV_MD5_BIG_ENDIAN
#endif
