#ifndef IMAGEVIEW_LICENSE_SHA256_H
#define IMAGEVIEW_LICENSE_SHA256_H

#include <string>

// Minimal self-contained SHA-256 / HMAC-SHA256 / Base64URL helpers used by the
// offline license verifier. Kept dependency-free so the library builds on every
// supported platform without pulling in a crypto library.
namespace EditionCrypto
{

// Raw 32-byte SHA-256 digest of @p data.
std::string Sha256(const std::string& data);

// Lower-case hex SHA-256 digest (64 characters).
std::string Sha256Hex(const std::string& data);

// HMAC-SHA256 over @p data with @p key. Returns the raw 32-byte digest.
std::string HmacSha256(const std::string& key, const std::string& data);

// URL-safe Base64 (no padding) of raw bytes.
std::string Base64UrlEncode(const std::string& data);

// Decode URL-safe Base64 (padding optional). Returns false on malformed input.
bool Base64UrlDecode(const std::string& text, std::string& out);

// Constant-time comparison for equal-length byte strings.
bool ConstantTimeEquals(const std::string& a, const std::string& b);

} // namespace EditionCrypto

#endif // IMAGEVIEW_LICENSE_SHA256_H
