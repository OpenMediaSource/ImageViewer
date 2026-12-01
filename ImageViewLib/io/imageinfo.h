//
// Created by xiaozhuai on 2021/4/1.
// https://github.com/xiaozhuai/imageinfo
//
//
// MIT License
//
// Copyright (c) 2021 xiaozhuai
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#pragma once
#ifndef IMAGEINFO_IMAGEINFO_H
#define IMAGEINFO_IMAGEINFO_H

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <sstream> 

#ifdef ANDROID
#include <android/asset_manager.h>
#endif

#ifndef II_HEADER_CACHE_SIZE
#define II_HEADER_CACHE_SIZE (1024)
#endif

// #define II_DISABLE_HEADER_CACHE

static_assert(sizeof(uint8_t) == 1, "sizeof(uint8_t) != 1");
static_assert(sizeof(int8_t) == 1, "sizeof(int8_t) != 1");
static_assert(sizeof(uint16_t) == 2, "sizeof(uint16_t) != 2");
static_assert(sizeof(int16_t) == 2, "sizeof(int16_t) != 2");
static_assert(sizeof(uint32_t) == 4, "sizeof(uint32_t) != 4");
static_assert(sizeof(int32_t) == 4, "sizeof(int32_t) != 4");
static_assert(sizeof(uint64_t) == 8, "sizeof(uint64_t) != 8");
static_assert(sizeof(int64_t) == 8, "sizeof(int64_t) != 8");

#ifdef __clang__
#pragma clang diagnostic push
#pragma ide diagnostic ignored "OCUnusedStructInspection"
#pragma ide diagnostic ignored "OCUnusedGlobalDeclarationInspection"
#endif

namespace imageinfo {

    enum Format {
        kFormatUnknown = 0,
        kFormatAvif,
        kFormatBmp,
        kFormatCur,
        kFormatDds,
        kFormatGif,
        kFormatHdr,
        kFormatHeic,
        kFormatIcns,
        kFormatIco,
        kFormatJ2k,
        kFormatJp2,
        kFormatJph,
        kFormatJpx,
        kFormatJpeg,
        kFormatKtx,
        kFormatPng,
        kFormatPsd,
        kFormatQoi,
        kFormatRaw,
        kFormatTiff,
        kFormatWebp,
        kFormatTga,
        kFormatPpm,
        kFormatPgm,
        kFormatPbm,
        kFormatXpm,
        kFormatXbm,
        kFormatRgba,
        kFormatRgb24,
        kFormatNv12,
        kFormatP010,
        kFormatI420,
        kFormatYuy2,
        kFormatYuyv,
        kFormatSvg,
        //
        FORMAT_END,
        FORMAT_COUNT = FORMAT_END - 1,
    };

    enum Error {
        kNoError = 0,
        kUnrecognizedFormat,
    };

    class FileReader {
    public:
        explicit FileReader(FILE* file) : file_(file) {}

        inline size_t Size() {
            if (file_ != nullptr) {
                fseek(file_, 0, SEEK_END);
                return ftell(file_);
            }
            else {
                return 0;
            }
        }

        inline void Read(void* buf, off_t offset, size_t size) {
            fseek(file_, offset, SEEK_SET);
            fread(buf, 1, size, file_);
        }

    private:
        FILE* file_ = nullptr;
    };

    class FilePathReader {
    public:
        explicit FilePathReader(const std::string& path) : file_(path, std::ios::in | std::ios::binary) {}

        ~FilePathReader() {
            if (file_.is_open()) {
                file_.close();
            }
        }

        inline size_t Size() {
            if (file_.is_open()) {
                file_.seekg(0, std::ios::end);
                return (size_t)file_.tellg();
            }
            else {
                return 0;
            }
        }

        inline void Read(void* buf, off_t offset, size_t size) {
            file_.seekg(offset, std::ios::beg);
            file_.read((char*)buf, (std::streamsize)size);
        }

    private:
        std::ifstream file_;
    };

    class FileStreamReader {
    public:
        explicit FileStreamReader(std::ifstream& file) : file_(file) {}

        inline size_t Size() {
            if (file_.is_open()) {
                file_.seekg(0, std::ios::end);
                return (size_t)file_.tellg();
            }
            else {
                return 0;
            }
        }

        inline void Read(void* buf, off_t offset, size_t size) {
            file_.seekg(offset, std::ios::beg);
            file_.read((char*)buf, (std::streamsize)size);
        }

    private:
        std::ifstream& file_;
    };

#ifdef ANDROID

    class AndroidAssetFileReader {
    public:
        explicit AndroidAssetFileReader(AAsset* file) : file_(file) {}

        inline size_t Size() const {
            if (file_ != nullptr) {
                return AAsset_getLength(file_);
            }
            else {
                return 0;
            }
        }

        inline void Read(void* buf, off_t offset, size_t size) {
            AAsset_seek(file_, offset, SEEK_SET);
            AAsset_read(file_, buf, size);
        }

    private:
        AAsset* file_ = nullptr;
    };

#endif

    struct RawData {
        RawData(const void* d, size_t s) : data(d), length(s) {}

        const void* data = nullptr;
        size_t length = 0;
    };

    class RawDataReader {
    public:
        explicit RawDataReader(RawData data) : data_(data) {}

        inline size_t Size() const { return data_.length; }

        inline void Read(void* buf, off_t offset, size_t size) const {
            assert(offset >= 0 && size <= data_.length && (size_t)offset <= data_.length - size);
            memcpy(buf, ((char*)data_.data) + offset, size);
        }

    private:
        RawData data_;
    };

    class Buffer {
    public:
        Buffer() = default;

        explicit Buffer(size_t size) { alloc(size); }

        inline void alloc(size_t size) {
            size_ = size;
            data_ = std::shared_ptr<uint8_t>(new uint8_t[size], std::default_delete<uint8_t[]>());
        }

        inline const uint8_t* Data() const { return data_.get(); }

        inline uint8_t* Data() { return data_.get(); }

        inline size_t Size() const { return size_; }

        inline uint8_t& operator[](size_t offset) { return data_.get()[offset]; }

        inline uint8_t operator[](size_t offset) const { return data_.get()[offset]; }

    public:
        inline uint8_t ReadU8(off_t offset) { return ReadInt<uint8_t>(offset, false); }

        inline int8_t ReadS8(off_t offset) { return ReadInt<int8_t>(offset, false); }

        inline uint16_t ReadU16LE(off_t offset) { return ReadInt<uint16_t>(offset, false); }

        inline uint16_t ReadU16BE(off_t offset) { return ReadInt<uint16_t>(offset, true); }

        inline int16_t ReadS16LE(off_t offset) { return ReadInt<int16_t>(offset, false); }

        inline int16_t ReadS16BE(off_t offset) { return ReadInt<int16_t>(offset, true); }

        inline uint32_t ReadU32LE(off_t offset) { return ReadInt<uint32_t>(offset, false); }

        inline uint32_t ReadU32BE(off_t offset) { return ReadInt<uint32_t>(offset, true); }

        inline int32_t ReadS32LE(off_t offset) { return ReadInt<int32_t>(offset, false); }

        inline int32_t ReadS32BE(off_t offset) { return ReadInt<int32_t>(offset, true); }

        inline uint64_t ReadU64LE(off_t offset) { return ReadInt<uint64_t>(offset, false); }

        inline uint64_t ReadU64BE(off_t offset) { return ReadInt<uint64_t>(offset, true); }

        inline int64_t ReadS64LE(off_t offset) { return ReadInt<int64_t>(offset, false); }

        inline int64_t ReadS64BE(off_t offset) { return ReadInt<int64_t>(offset, true); }

        template <typename T>
        inline T ReadInt(off_t offset, bool swapEndian = false) {
            T val = *((T*)(Data() + offset));
            return swapEndian ? SwapEndian<T>(val) : val;
        }

        inline std::string ReadString(off_t offset, size_t size) { return std::string((char*)Data() + offset, size); }

        inline std::string ToString() { return std::string((char*)Data(), Size()); }

        inline bool Cmp(off_t offset, size_t size, const void* buf) {
            if (offset < 0 || (size_t)offset + size > size_) return false;
            return memcmp(Data() + offset, buf, size) == 0;
        }

        inline bool CmpAnyOf(off_t offset, size_t size, const std::initializer_list<const void*>& bufs) {
            return std::any_of(bufs.begin(), bufs.end(),
                [this, offset, size](const void* buf) { return memcmp(Data() + offset, buf, size) == 0; });
        }

    private:
        template <typename T>
        static inline T SwapEndian(T u) {
            union {
                T u;
                uint8_t u8[sizeof(T)];
            } src{}, dst{};
            src.u = u;
            for (size_t k = 0; k < sizeof(T); k++) {
                dst.u8[k] = src.u8[sizeof(T) - k - 1];
            }
            return dst.u;
        }

    private:
        std::shared_ptr<uint8_t> data_ = nullptr;
        size_t size_ = 0;
    };

    using ReadFunc = std::function<void(void* buf, off_t offset, size_t size)>;

    class ReadInterface {
    public:
        ReadInterface() = delete;

        ReadInterface(ReadFunc& read_func, size_t length) : read_func_(read_func), length_(length) {
#ifndef II_DISABLE_HEADER_CACHE
            header_cache_.alloc((std::min)((size_t)II_HEADER_CACHE_SIZE, length));
            Read(header_cache_.Data(), 0, header_cache_.Size());
#endif
        }

        inline Buffer ReadBuffer(off_t offset, size_t size) {
            assert(offset >= 0);
            assert(offset + size <= length_);
            Buffer buffer(size);
#ifndef II_DISABLE_HEADER_CACHE
            if (offset + size <= header_cache_.Size()) {
                memcpy(buffer.Data(), header_cache_.Data() + offset, size);
            }
            else if (offset < header_cache_.Size() && header_cache_.Size() - offset >= (II_HEADER_CACHE_SIZE / 4)) {
                size_t head = header_cache_.Size() - offset;
                memcpy(buffer.Data(), header_cache_.Data() + offset, head);
                Read(buffer.Data() + head, offset + (off_t)head, size - head);
            }
            else {
                Read(buffer.Data(), offset, size);
            }
#else
            Read(buffer.Data(), offset, size);
#endif
            return buffer;
        }

        inline size_t length() const { return length_; }

    private:
        inline void Read(void* buf, off_t offset, size_t size) { read_func_(buf, offset, size); }

    private:
        ReadFunc& read_func_;
        size_t length_ = 0;
#ifndef II_DISABLE_HEADER_CACHE
        Buffer header_cache_;
#endif
    };

    class ImageSize {
    public:
        ImageSize() = default;

        ImageSize(int64_t width, int64_t height) : width(width), height(height) {}

        inline bool operator==(const ImageSize& rhs) const { return width == rhs.width && height == rhs.height; }

        inline int64_t operator[](int index) const {
            assert(index >= 0 && index < 2);
            return index == 0 ? width : height;
        }

        int64_t width = -1;
        int64_t height = -1;
    };

    using EntrySizes = std::vector<ImageSize>;

    class ImageInfo {
    public:
        ImageInfo() = default;
        explicit ImageInfo(Error error) : error_(error) {}
        ImageInfo(Format format, const char* ext, const char* fullExt, const char* mimetype)
            : format_(format), ext_(ext), full_ext_(fullExt), mimetype_(mimetype) {
        }

    public:
        inline void SetSize(const ImageSize& size) { size_ = size; }

        inline void SetSize(int64_t width, int64_t height) { size_ = ImageSize(width, height); }

        inline void SetSize(int64_t width, int64_t height, int channels) { size_ = ImageSize(width, height);channels_ = channels; }

        inline void SetBitDepth(int64_t bitDepth) { bit_depth_ = bitDepth; }

        inline void SetEntrySizes(const EntrySizes& entrySizes) { entry_sizes_ = entrySizes; }

        inline void AddEntrySize(const ImageSize& size) { entry_sizes_.emplace_back(size); }

        inline void AddEntrySize(int64_t width, int64_t height) { entry_sizes_.emplace_back(width, height); }

    public:
        inline explicit operator bool() const { return error_ == kNoError; }

        inline bool ok() const { return error_ == kNoError; }

        inline Error error() const { return error_; }

        inline const char* GetErrorMsg() const {
            switch (error_) {
            case kNoError:
                return "No error";
            case kUnrecognizedFormat:
                return "Unrecognized format";
            default:
                return "Unknown error";
            }
        }

        inline Format GetFormat() const { return format_; }

        inline int64_t Channels() const { return channels_; }

        inline int64_t GetBitDepth() const { return bit_depth_; }

        inline const char* GetExt() const { return ext_; }

        inline const char* GetFullExt() const { return full_ext_; }

        inline const char* GetMimeType() const { return mimetype_; }

        inline const ImageSize& GetSize() const { return size_; }

        inline const EntrySizes& GetEntrySizes() const { return entry_sizes_; }

    private:
        Format format_ = kFormatUnknown;
        const char* ext_ = "";
        const char* full_ext_ = "";
        const char* mimetype_ = "";
        ImageSize size_;
        int64_t channels_ = 0;
        int64_t bit_depth_ = 0;
        EntrySizes entry_sizes_;
        Error error_ = kNoError;
    };

    inline bool IsNumeric(const std::string& str) {
        return !str.empty() && std::all_of(str.begin(), str.end(), ::isdigit);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://nokiatech.github.io/heif/technical.html
    // https://www.jianshu.com/p/b016d10a087d
    // https://github.com/ksvc/MediaParser
    inline bool TryAvifHeic(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 4) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 4);
        uint32_t ftypBoxLength = buffer.ReadU32BE(0);
        if (uint64_t(length) < uint64_t(ftypBoxLength) + 12) {
            return false;
        }
        buffer = ri.ReadBuffer(0, ftypBoxLength + 12);
        if (!buffer.Cmp(4, 4, "ftyp")) {
            return false;
        }

        /**
         * Major Brand
         *
         * AVIF: "avif", "avis"
         * HEIF: "mif1", "msf1"
         * HEIC: "heic", "heix", "hevc", "hevx"
         *
         */
        if (!buffer.CmpAnyOf(8, 4, { "avif", "avis", "mif1", "msf1", "heic", "heix", "hevc", "hevx" })) {
            return false;
        }

        if (ftypBoxLength < 16 || (ftypBoxLength - 16) % 4 != 0) {
            return false;
        }
        uint32_t compatibleBrandSize = (ftypBoxLength - 16) / 4;
        std::unordered_set<std::string> compatibleBrands;
        for (uint32_t i = 0; i < compatibleBrandSize; ++i) {
            compatibleBrands.insert(buffer.ReadString(16 + i * 4, 4));
        }

        Format format;
        const char* ext;
        const char* fullExt;
        const char* mimetype;
        if (compatibleBrands.find("avif") != compatibleBrands.end() || buffer.Cmp(8, 4, "avif")) {
            format = kFormatAvif;
            ext = "avif";
            fullExt = "avif";
            mimetype = "image/avif";
        }
        else if (compatibleBrands.find("heic") != compatibleBrands.end() ||
                 compatibleBrands.find("heix") != compatibleBrands.end() ||
                 compatibleBrands.find("hevc") != compatibleBrands.end() ||
                 compatibleBrands.find("hevx") != compatibleBrands.end() ||
                 buffer.CmpAnyOf(8, 4, { "heic", "heix", "hevc", "hevx" })) {
            // heix/hevc/hevx are HEVC (HEIC) brands that commonly carry 10-bit
            // or 12-bit frames; treat them as HEIC so bit depth can be probed.
            format = kFormatHeic;
            ext = "heic";
            fullExt = "heic";
            mimetype = "image/heic";
        }
        else {
            return false;
        }

        if (!buffer.Cmp(ftypBoxLength + 4, 4, "meta")) {
            return false;
        }

        uint32_t metaLength = buffer.ReadU32BE(ftypBoxLength);

        if (uint64_t(length) < uint64_t(ftypBoxLength) + 12 + uint64_t(metaLength)) {
            return false;
        }

        buffer = ri.ReadBuffer(ftypBoxLength + 12, metaLength);

        off_t offset = 0;
        off_t end = metaLength;

        /**
         * find ispe box
         *
         * meta
         *   - ...
         *   - iprp
         *       - ...
         *       - ipco
         *           - ...
         *           - ispe
         */
        uint16_t pitmId = 0;
        std::unordered_map<uint16_t, std::unordered_set<uint8_t>> ipmaMap;
        off_t ipcoStart = 0;
        off_t ipcoEnd = 0;
        uint8_t ipcoChildIndex = 1;
        std::unordered_map<uint8_t, ImageSize> ispeMap;
        std::unordered_map<uint8_t, uint8_t> irotMap;
        // Bit depth per ipco property index. `pixi` is authoritative (actual
        // pixel information); the AV1/HEVC codec config boxes are the fallback
        // for files that omit it.
        std::unordered_map<uint8_t, int> pixiBitDepthMap;
        std::unordered_map<uint8_t, int> codecBitDepthMap;
        while (offset < end) {
            if (offset + 8 > end) {
                break;
            }
            uint32_t boxSize = buffer.ReadU32BE(offset);
            if (boxSize < 8 || uint64_t(offset) + uint64_t(boxSize) > uint64_t(end)) {
                break;
            }
            if (buffer.Cmp(offset + 4, 4, "pitm")) {
                if (boxSize < 14) {
                    return false;
                }
                pitmId = buffer.ReadU16BE(offset + 12);
                offset += boxSize;
            }
            else if (buffer.Cmp(offset + 4, 4, "ipma")) {
                if (boxSize < 16) {
                    return false;
                }
                uint16_t entryCount = buffer.ReadU16BE(offset + 14);
                off_t t = offset + 16;
                for (uint16_t i = 0; i < entryCount; ++i) {
                    if (t + 2 > offset + boxSize) {
                        return false;
                    }
                    uint16_t itemId = buffer.ReadU16BE(t);
                    t += 2;
                    if (t + 1 > offset + boxSize) {
                        return false;
                    }
                    uint8_t indexCount = buffer.ReadU8(t);
                    t += 1;
                    if (t + indexCount > offset + boxSize) {
                        return false;
                    }
                    std::unordered_set<uint8_t> indices;
                    for (uint8_t j = 0; j < indexCount; ++j, ++t) {
                        auto index = buffer.ReadU8(t) & 0x0F;
                        indices.insert(index);
                    }
                    ipmaMap[itemId] = indices;
                }
                offset += boxSize;
            }
            else if (buffer.Cmp(offset + 4, 4, "iprp")) {
                offset += 8;
            }
            else if (buffer.Cmp(offset + 4, 4, "ipco")) {
                ipcoStart = offset;
                ipcoEnd = offset + boxSize;
                offset += 8;
            }
            else if (buffer.Cmp(offset + 4, 4, "ispe")) {
                if (boxSize < 20) {
                    return false;
                }
                auto width = buffer.ReadU32BE(offset + 12);
                auto height = buffer.ReadU32BE(offset + 16);
                ispeMap[ipcoChildIndex] = ImageSize(width, height);
                ipcoChildIndex++;
                offset += boxSize;
            }
            else if (buffer.Cmp(offset + 4, 4, "irot")) {
                if (boxSize < 9) {
                    return false;
                }
                uint8_t irot = buffer.ReadU8(offset + 8);
                irotMap[ipcoChildIndex] = irot;
                ipcoChildIndex++;
                offset += boxSize;
            }
            else if (buffer.Cmp(offset + 4, 4, "pixi")) {
                // PixelInformationProperty (FullBox): num_channels at +12 and
                // bits_per_channel[] starting at +13. Channel 0 is luma, which
                // is what callers treat as the image's bit depth.
                if (boxSize >= 13) {
                    uint8_t numChannels = buffer.ReadU8(offset + 12);
                    if (numChannels > 0 && boxSize >= 13u + numChannels) {
                        pixiBitDepthMap[ipcoChildIndex] = buffer.ReadU8(offset + 13);
                    }
                }
                ipcoChildIndex++;
                offset += boxSize;
            }
            else if (buffer.Cmp(offset + 4, 4, "av1C")) {
                // AV1CodecConfigurationBox: marker/version at +8, then
                // seq_tier/high_bitdepth/twelve_bit packed at +10.
                if (boxSize >= 11 && (buffer.ReadU8(offset + 8) & 0x80)) {
                    uint8_t flags = buffer.ReadU8(offset + 10);
                    const bool highBitDepth = (flags & 0x40) != 0;
                    const bool twelveBit = (flags & 0x20) != 0;
                    codecBitDepthMap[ipcoChildIndex] =
                        !highBitDepth ? 8 : (twelveBit ? 12 : 10);
                }
                ipcoChildIndex++;
                offset += boxSize;
            }
            else if (buffer.Cmp(offset + 4, 4, "hvcC")) {
                // HEVCDecoderConfigurationRecord: bitDepthLumaMinus8 occupies
                // the low 3 bits of the byte at +25.
                if (boxSize >= 26) {
                    codecBitDepthMap[ipcoChildIndex] =
                        8 + (buffer.ReadU8(offset + 25) & 0x07);
                }
                ipcoChildIndex++;
                offset += boxSize;
            }
            else {
                if (offset > ipcoStart && offset < ipcoEnd) {
                    ipcoChildIndex++;
                }
                offset += boxSize;
            }
        }

        auto ipmaIt = ipmaMap.find(pitmId);
        if (ipmaIt == ipmaMap.end()) {
            return false;
        }
        auto& indices = ipmaIt->second;
        uint8_t irot = 0;
        for (const auto& pair : irotMap) {
            auto index = pair.first;
            if (indices.find(index) != indices.end()) {
                irot = pair.second;
                break;
            }
        }
        for (const auto& pair : ispeMap) {
            auto index = pair.first;
            if (indices.find(index) != indices.end()) {
                auto size = pair.second;
                if (irot == 1 || irot == 3 || irot == 6 || irot == 7) {
                    std::swap(size.width, size.height);
                }
                info = ImageInfo(format, ext, fullExt, mimetype);
                info.SetSize(size);

                // Prefer pixi (actual pixel information), then fall back to the
                // codec configuration box. Leave 0 when neither is associated
                // with the primary item so callers can probe via libheif.
                int bitDepth = 0;
                for (const auto& depth : pixiBitDepthMap) {
                    if (indices.find(depth.first) != indices.end()) {
                        bitDepth = depth.second;
                        break;
                    }
                }
                if (bitDepth == 0) {
                    for (const auto& depth : codecBitDepthMap) {
                        if (indices.find(depth.first) != indices.end()) {
                            bitDepth = depth.second;
                            break;
                        }
                    }
                }
                info.SetBitDepth(bitDepth);
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/bmp/corion.htm
    inline bool TryBmp(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 26) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 26);
        if (!buffer.Cmp(0, 2, "BM")) {
            return false;
        }

        info = ImageInfo(kFormatBmp, "bmp", "bmp", "image/bmp");
        // bmp height can be negative, it means flip Y
        info.SetSize(                        //
            buffer.ReadS32LE(18),           //
            std::abs(buffer.ReadS32LE(22))  //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool TryCurIco(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 6) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 6);

        Format format;
        const char* ext;
        const char* fullExt;
        const char* mimetype;
        if (buffer.Cmp(0, 4, "\x00\x00\x01\x00")) {
            format = kFormatIco;
            ext = "ico";
            fullExt = "ico";
            mimetype = "image/ico";
        }
        else if (buffer.Cmp(0, 4, "\x00\x00\x02\x00")) {
            format = kFormatCur;
            ext = "cur";
            fullExt = "cur";
            mimetype = "image/cur";
        }
        else {
            return false;
        }

        uint16_t entryCount = buffer.ReadU16LE(4);
        if (entryCount == 0) {
            return false;
        }
        const int entrySize = 16;
        off_t entryTotalSize = entryCount * entrySize;

        off_t offset = 6;
        if (length < offset + entryTotalSize) {
            return false;
        }
        buffer = ri.ReadBuffer(offset, entryTotalSize);
        offset += entryTotalSize;

        EntrySizes sizes;

        for (int i = 0; i < entryCount; ++i) {
            uint8_t w1 = buffer.ReadU8(i * entrySize);
            uint8_t h1 = buffer.ReadU8(i * entrySize + 1);
            int64_t w2 = w1 == 0 ? 256 : w1;
            int64_t h2 = h1 == 0 ? 256 : h1;
            sizes.emplace_back(w2, h2);

            uint32_t bytes = buffer.ReadU32LE(i * entrySize + 8);
            offset += bytes;
        }

        if (length < (size_t)offset) {
            return false;
        }

        info = ImageInfo(format, ext, fullExt, mimetype);
        info.SetEntrySizes(sizes);
        info.SetSize(sizes.front());
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool TryDds(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 20) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 20);
        if (!buffer.Cmp(0, 4, "DDS ")) {
            return false;
        }

        info = ImageInfo(kFormatDds, "dds", "dds", "image/dds");
        info.SetSize(               //
            buffer.ReadU32LE(16),  //
            buffer.ReadU32LE(12)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/gif/corion.htm
    inline bool TryGif(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 10) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 10);
        if (!buffer.CmpAnyOf(0, 6, { "GIF87a", "GIF89a" })) {
            return false;
        }

        info = ImageInfo(kFormatGif, "gif", "gif", "image/gif");
        info.SetSize(              //
            buffer.ReadU16LE(6),  //
            buffer.ReadU16LE(8)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // http://paulbourke.net/dataformats/pic/
    inline bool TryHdr(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 6) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 6);
        if (!buffer.CmpAnyOf(0, 6, { "#?RGBE", "#?XYZE" })) {
            if (length < 10) {
                return false;
            }
            buffer = ri.ReadBuffer(0, 10);
            if (!buffer.Cmp(0, 10, "#?RADIANCE")) {
                return false;
            }
        }

        const size_t piece = 64;
        std::string header;
        size_t resolutionStart = 0;
        std::string resolution;
        off_t offset = 0;
        while (offset < length) {
            buffer = ri.ReadBuffer(offset, std::min<size_t>(length - offset, piece));
            if (buffer.Size() == 0) {
                break;
            }
            offset += (off_t)buffer.Size();
            header += buffer.ToString();
            if (resolutionStart == 0) {
                auto pos = header.find("\n\n");
                if (pos == std::string::npos) {
                    continue;
                }
                resolutionStart = pos + 2;
            }
            auto pos = header.find('\n', resolutionStart);
            if (pos != std::string::npos) {
                resolution = header.substr(resolutionStart, pos - resolutionStart);
                break;
            }
        }
        if (resolution.empty()) {
            return false;
        }
        auto p0 = resolution.find(' ');
        if (p0 == std::string::npos) {
            return false;
        }
        auto p1 = resolution.find(' ', p0 + 1);
        if (p1 == std::string::npos) {
            return false;
        }
        auto p2 = resolution.find(' ', p1 + 1);
        if (p2 == std::string::npos) {
            return false;
        }
        auto yStr = resolution.substr(p0 + 1, p1 - p0 - 1);
        auto xStr = resolution.substr(p2 + 1);
        if (!IsNumeric(xStr) || !IsNumeric(yStr)) {
            return false;
        }
        auto SafeStou32 = [](const std::string& str, uint32_t& result) {
            if (str.empty()) {
                return false;
            }
            result = 0;
            uint32_t limit = std::numeric_limits<uint32_t>::max() / 10;
            uint32_t LimitMod = std::numeric_limits<uint32_t>::max() % 10;
            for (char c : str) {
                if (c < '0' || c > '9') {
                    return false;
                }
                int digit = c - '0';
                if (result > limit || (result == limit && digit > LimitMod)) {
                    return false;
                }
                result = result * 10 + digit;
            }
            return true;
            };
        uint32_t x, y;
        if (!SafeStou32(xStr, x) || !SafeStou32(yStr, y)) {
            return false;
        }
        if (x == 0 || y == 0) {
            return false;
        }
        info = ImageInfo(kFormatHdr, "hdr", "hdr", "image/vnd.radiance");
        info.SetSize(x, y);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool TryIcns(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 8) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 8);
        uint32_t fileLength = buffer.ReadU32BE(4);
        if (!buffer.Cmp(0, 4, "icns") || fileLength != length) {
            return false;
        }

        static const std::unordered_map<std::string, int64_t> sizeMap = {
            {"ICON",   32},
            {"ICN#",   32},
            {"icm#",   16},
            {"icm4",   16},
            {"icm8",   16},
            {"ics#",   16},
            {"ics4",   16},
            {"ics8",   16},
            {"is32",   16},
            {"s8mk",   16},
            {"icl4",   32},
            {"icl8",   32},
            {"il32",   32},
            {"l8mk",   32},
            {"ich#",   48},
            {"ich4",   48},
            {"ich8",   48},
            {"ih32",   48},
            {"h8mk",   48},
            {"it32",  128},
            {"t8mk",  128},
            {"icp4",   16},
            {"icp5",   32},
            {"icp6",   64},
            {"ic07",  128},
            {"ic08",  256},
            {"ic09",  512},
            {"ic10", 1024},
            {"ic11",   32},
            {"ic12",   64},
            {"ic13",  256},
            {"ic14",  512},
            {"ic04",   16},
            {"ic05",   32},
            {"icsB",   36},
            {"icsb",   18},
        };

        int64_t maxSize = 0;
        EntrySizes entrySizes;

        off_t offset = 8;
        while (offset + 8 <= length) {
            buffer = ri.ReadBuffer(offset, 8);
            auto type = buffer.ReadString(0, 4);
            uint32_t entrySize = buffer.ReadU32BE(4);
            auto it = sizeMap.find(type);
            if (it != sizeMap.end()) {
                int64_t s = it->second;
                entrySizes.emplace_back(s, s);
                maxSize = std::max(maxSize, s);
            }
            else {
                return false;
            }
            offset += entrySize;
        }

        info = ImageInfo(kFormatIcns, "icns", "icns", "image/icns");
        info.SetSize(maxSize, maxSize);
        info.SetEntrySizes(entrySizes);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://docs.fileformat.com/image/jp2/
    // https://docs.fileformat.com/image/jpx/
    inline bool TryJpeg2000CodeStream(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 16) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 16);

        // SOC and SIZ
        if (buffer.Cmp(0, 2, "\xFF\x4F") && buffer.Cmp(2, 2, "\xFF\x51")) {
            uint16_t sizLength = buffer.ReadU16BE(4);
            if (length < sizLength + 4) {
                return false;
            }
            info = ImageInfo(kFormatJ2k, "j2k", "j2k", "image/j2k");
            info.SetSize(              //
                buffer.ReadU32BE(8),  //
                buffer.ReadU32BE(12)  //
            );
            return true;
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://docs.fileformat.com/image/jp2/
    // https://docs.fileformat.com/image/jpx/
    inline bool TryJpeg2000(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 8) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 8);

        if (!buffer.Cmp(4, 4, "jP  ")) {
            return false;
        }

        uint32_t signatureLength = buffer.ReadU32BE(0);
        off_t offset = signatureLength;

        if (length < offset + 12) {
            return false;
        }

        buffer = ri.ReadBuffer(offset, 12);
        if (!buffer.Cmp(4, 4, "ftyp")) {
            return false;
        }

        Format format;
        const char* ext;
        const char* fullExt;
        const char* mimetype;
        if (buffer.Cmp(8, 4, "jp2 ")) {
            format = kFormatJp2;
            ext = "jp2";
            fullExt = "jp2";
            mimetype = "image/jp2";
        }
        else if (buffer.Cmp(8, 4, "jph ")) {
            format = kFormatJph;
            ext = "jph";
            fullExt = "jph";
            mimetype = "image/jph";
        }
        else if (buffer.Cmp(8, 4, "jpx ")) {
            format = kFormatJpx;
            ext = "jpx";
            fullExt = "jpx";
            mimetype = "image/jpx";
        }
        else {
            return false;
        }

        uint32_t ftypLength = buffer.ReadU32BE(0);
        offset += ftypLength;

        while (offset + 24 <= length) {
            buffer = ri.ReadBuffer(offset, 24);
            if (buffer.Cmp(4, 4, "jp2h")) {
                if (buffer.Cmp(12, 4, "ihdr")) {
                    info = ImageInfo(format, ext, fullExt, mimetype);
                    info.SetSize(               //
                        buffer.ReadU32BE(20),  //
                        buffer.ReadU32BE(16)   //
                    );
                    return true;
                }
                else {
                    return false;
                }
            }
            uint32_t boxLength = buffer.ReadU32BE(0);
            offset += boxLength;
        }
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/jpeg/corion.htm
    inline bool TryJpg(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 2) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 2);
        if (!buffer.Cmp(0, 2, "\xFF\xD8")) {
            return false;
        }

        uint16_t orientation = 1;
        off_t offset = 2;
        while (offset + 9 <= length) {
            buffer = ri.ReadBuffer(offset, 9);
            uint16_t sectionSize = buffer.ReadU16BE(2);
            if (!buffer.Cmp(0, 1, "\xFF")) {
                // skip garbage bytes
                offset += 1;
                continue;
            }

            // 0xFFE1 is application 1 (APP1)
            if (buffer.Cmp(0, 2, "\xFF\xE1")) {
                if (offset + sectionSize + 2 > length) {
                    return false;
                }
                buffer = ri.ReadBuffer(offset, sectionSize + 2);
                if (buffer.Cmp(4, 5, "Exif\0")) {
                    bool bigEndian = !buffer.Cmp(10, 1, "I");
                    auto firstIfdOffset = buffer.ReadInt<uint32_t>(14, bigEndian);
                    if (firstIfdOffset < 8 || uint64_t(firstIfdOffset) + 12 > uint64_t(sectionSize + 2)) {
                        return false;
                    }
                    auto ifdMainEntriesCount = buffer.ReadInt<uint16_t>(firstIfdOffset + 10, bigEndian);
                    for (uint16_t i = 0; i < ifdMainEntriesCount; ++i) {
                        off_t entryOffset = firstIfdOffset + 12 + (off_t)i * 12;
                        if (entryOffset + 12 > sectionSize + 2) {
                            return false;
                        }
                        auto tag = buffer.ReadInt<uint16_t>(entryOffset, bigEndian);
                        if (tag == 274) {  // Orientation Tag
                            orientation = buffer.ReadInt<uint16_t>(entryOffset + 8, bigEndian);
                        }
                    }
                }
                offset += sectionSize + 2;
                continue;
            }

            // 0xFFC0 is baseline standard (SOF0)
            // 0xFFC1 is baseline optimized (SOF1)
            // 0xFFC2 is progressive (SOF2)
            if (buffer.CmpAnyOf(0, 2, { "\xFF\xC0", "\xFF\xC1", "\xFF\xC2" })) {
                info = ImageInfo(kFormatJpeg, "jpg", "jpeg", "image/jpeg");
                ImageSize size(buffer.ReadU16BE(7), buffer.ReadU16BE(5));
                if (orientation == 5 || orientation == 6 || orientation == 7 || orientation == 8) {
                    std::swap(size.width, size.height);
                }
                info.SetSize(size);
                return true;
            }
            offset += sectionSize + 2;
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.khronos.org/registry/KTX/specs/1.0/ktxspecV1.html
    inline bool TryKtx(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 44) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 44);
        if (!buffer.Cmp(0, 12, "\xABKTX 11\xBB\r\n\x1A\n")) {
            return false;
        }

        info = ImageInfo(kFormatKtx, "ktx", "ktx", "image/ktx");
        info.SetSize(               //
            buffer.ReadU32LE(36),  //
            buffer.ReadU32LE(40)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/png/corion.htm
    inline bool TryPng(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 24) {
            return false;
        }

        auto buffer = ri.ReadBuffer(0, std::min<size_t>(length, 40));
        if (!buffer.Cmp(0, 4, "\x89PNG")) {
            return false;
        }

        std::string firstChunkType = buffer.ReadString(12, 4);
        if (firstChunkType == "IHDR") {
            info = ImageInfo(kFormatPng, "png", "png", "image/png");
            info.SetSize(               //
                buffer.ReadU32BE(16),  //
                buffer.ReadU32BE(20)   //
            );
            return true;
        }
        else if (firstChunkType == "CgBI") {
            if (buffer.Size() >= 40 && buffer.ReadString(28, 4) == "IHDR") {
                info = ImageInfo(kFormatPng, "png", "png", "image/png");
                info.SetSize(               //
                    buffer.ReadU32BE(32),  //
                    buffer.ReadU32BE(36)   //
                );
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool TryPsd(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 22) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 22);
        if (!buffer.Cmp(0, 6, "8BPS\x00\x01")) {
            return false;
        }

        info = ImageInfo(kFormatPsd, "psd", "psd", "image/psd");
        info.SetSize(               //
            buffer.ReadU32BE(18),  //
            buffer.ReadU32BE(14)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool TryQoi(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 12) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 12);
        if (!buffer.Cmp(0, 4, "qoif")) {
            return false;
        }

        info = ImageInfo(kFormatQoi, "qoi", "qoi", "image/qoi");
        info.SetSize(              //
            buffer.ReadU32BE(4),  //
            buffer.ReadU32BE(8)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/tiff/corion.htm
    inline bool TryTiff(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 8) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, 8);
        if (!buffer.CmpAnyOf(0, 2, { "\x49\x49", "\x4D\x4D" })) {
            return false;
        }
        bool swapEndian = buffer[0] == 0x4D;

        auto tiffVersion = buffer.ReadInt<uint16_t>(2, swapEndian);
        if (tiffVersion == 0x2A) {
            auto offset = buffer.ReadInt<uint32_t>(4, swapEndian);
            if (uint64_t(length) < uint64_t(offset) + 2) {
                return false;
            }

            buffer = ri.ReadBuffer(offset, 2);

            auto numEntry = buffer.ReadInt<uint16_t>(0, swapEndian);
            offset += 2;

            int64_t width = -1;
            int64_t height = -1;
            for (uint16_t i = 0; i < numEntry && (width == -1 || height == -1); ++i, offset += 12) {
                if (uint64_t(length) < uint64_t(offset) + 12) {
                    return false;
                }
                buffer = ri.ReadBuffer(offset, 12);

                auto tag = buffer.ReadInt<uint16_t>(0, swapEndian);
                auto type = buffer.ReadInt<uint16_t>(2, swapEndian);

                if (tag == 256) {  // Found ImageWidth entry
                    if (type == 3) {
                        width = buffer.ReadInt<uint16_t>(8, swapEndian);
                    }
                    else if (type == 4) {
                        width = buffer.ReadInt<uint32_t>(8, swapEndian);
                    }
                }
                else if (tag == 257) {  // Found ImageHeight entry
                    if (type == 3) {
                        height = buffer.ReadInt<uint16_t>(8, swapEndian);
                    }
                    else if (type == 4) {
                        height = buffer.ReadInt<uint32_t>(8, swapEndian);
                    }
                }
            }

            bool ok = width != -1 && height != -1;
            if (ok) {
                info = ImageInfo(kFormatTiff, "tiff", "tiff", "image/tiff");
                info.SetSize(width, height);
            }
            return ok;
        }
        else if (tiffVersion == 0x2B) {
            if (length < 16) {
                return false;
            }
            auto byteSize = buffer.ReadInt<uint16_t>(4, swapEndian);
            auto zero = buffer.ReadInt<uint16_t>(6, swapEndian);
            if (byteSize != 8 || zero != 0) {
                return false;
            }
            buffer = ri.ReadBuffer(8, 8);
            auto offset = buffer.ReadInt<uint64_t>(0, swapEndian);
            if (uint64_t(length) < offset + 8 || offset > std::numeric_limits<off_t>::max() - 8) {
                return false;
            }
            buffer = ri.ReadBuffer((off_t)offset, 8);
            auto numEntry = buffer.ReadInt<uint64_t>(0, swapEndian);
            offset += 8;

            int64_t width = -1;
            int64_t height = -1;
            for (uint64_t i = 0; i < numEntry && (width == -1 || height == -1); ++i, offset += 20) {
                if (uint64_t(length) < offset + 20 || offset > std::numeric_limits<off_t>::max() - 20) {
                    return false;
                }
                buffer = ri.ReadBuffer((off_t)offset, 20);

                auto tag = buffer.ReadInt<uint16_t>(0, swapEndian);
                auto type = buffer.ReadInt<uint16_t>(2, swapEndian);

                if (tag == 256) {  // Found ImageWidth entry
                    if (type == 3) {
                        width = buffer.ReadInt<uint16_t>(12, swapEndian);
                    }
                    else if (type == 4) {
                        width = buffer.ReadInt<uint32_t>(12, swapEndian);
                    }
                    else if (type == 16) {
                        auto w = buffer.ReadInt<uint64_t>(12, swapEndian);
                        if (w > std::numeric_limits<int64_t>::max()) {
                            // TODO: Size > INT64_MAX is not supported
                            return false;
                        }
                        width = (int64_t)w;
                    }
                }
                else if (tag == 257) {  // Found ImageHeight entry
                    if (type == 3) {
                        height = buffer.ReadInt<uint16_t>(12, swapEndian);
                    }
                    else if (type == 4) {
                        height = buffer.ReadInt<uint32_t>(12, swapEndian);
                    }
                    else if (type == 16) {
                        auto h = buffer.ReadInt<uint64_t>(12, swapEndian);
                        if (h > std::numeric_limits<int64_t>::max()) {
                            // TODO: Size > INT64_MAX is not supported
                            return false;
                        }
                        height = (int64_t)h;
                    }
                }
            }

            bool ok = width != -1 && height != -1;
            if (ok) {
                info = ImageInfo(kFormatTiff, "tiff", "tiff", "image/tiff");
                info.SetSize(width, height);
            }
            return ok;
        }
        else {
            return false;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://developers.google.com/speed/webp/docs/riffContainer
    inline bool TryWebp(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 16) {
            return false;
        }
        auto buffer = ri.ReadBuffer(0, std::min<size_t>(length, 30));
        if (!buffer.Cmp(0, 4, "RIFF") || !buffer.Cmp(8, 4, "WEBP")) {
            return false;
        }

        std::string type = buffer.ReadString(12, 4);
        if (type == "VP8 " && buffer.Size() >= 30) {
            info = ImageInfo(kFormatWebp, "webp", "webp", "image/webp");
            info.SetSize(                        //
                buffer.ReadU16LE(26) & 0x3FFF,  //
                buffer.ReadU16LE(28) & 0x3FFF   //
            );
            return true;
        }
        else if (type == "VP8L" && buffer.Size() >= 25) {
            uint32_t n = buffer.ReadU32LE(21);
            info = ImageInfo(kFormatWebp, "webp", "webp", "image/webp");
            info.SetSize(                //
                (n & 0x3FFF) + 1,         //
                ((n >> 14) & 0x3FFF) + 1  //
            );
            return true;
        }
        else if (type == "VP8X" && buffer.Size() >= 30) {
            uint8_t extendedHeader = buffer.ReadU8(20);
            bool validStart = (extendedHeader & 0xc0) == 0;
            bool validEnd = (extendedHeader & 0x01) == 0;
            if (validStart && validEnd) {
                info = ImageInfo(kFormatWebp, "webp", "webp", "image/webp");
                info.SetSize(                                        //
                    (buffer.ReadU32LE(24) & 0x00FFFFFF) + 1,        //
                    ((buffer.ReadU32LE(26) & 0xFFFFFF00) >> 8) + 1  //
                );
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // TODO Not rigorous enough, keep it as last detector
    // https://www.fileformat.info/format/tga/corion.htm
    inline bool TryTga(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 18) {
            return false;
        }

        auto buffer = ri.ReadBuffer((off_t)(length - 18), 18);

        if (buffer.Cmp(0, 18, "TRUEVISION-XFILE.\x00")) {
            if (length < 18 + 16) {
                return false;
            }
            buffer = ri.ReadBuffer(0, 18);
            info = ImageInfo(kFormatTga, "tga", "tga", "image/tga");
            info.SetSize(               //
                buffer.ReadU16LE(12),  //
                buffer.ReadU16LE(14)   //
            );
            return true;
        }

        buffer = ri.ReadBuffer(0, 18);

        uint8_t idLen = buffer.ReadU8(0);
        if (length < (size_t)idLen + 18) {
            return false;
        }

        uint8_t colorMapType = buffer.ReadU8(1);
        uint8_t imageType = buffer.ReadU8(2);
        uint16_t firstColorMapEntryIndex = buffer.ReadU16LE(3);
        uint16_t colorMapLength = buffer.ReadU16LE(5);
        uint8_t colorMapEntrySize = buffer.ReadU8(7);
        // uint16_t xOrigin = buffer.ReadU16LE(8);
        // uint16_t yOrigin = buffer.ReadU16LE(10);
        uint16_t w = buffer.ReadU16LE(12);
        uint16_t h = buffer.ReadU16LE(14);
        // uint8_t pixelDepth = buffer.ReadU8(16);
        // uint8_t flags = buffer.ReadU8(17);

        if (colorMapType == 0) {  // no color map
            if (imageType == 0 || imageType == 2 || imageType == 3 || imageType == 10 || imageType == 11 ||
                imageType == 32 || imageType == 33) {
                if (firstColorMapEntryIndex == 0 && colorMapLength == 0 && colorMapEntrySize == 0) {
                    info = ImageInfo(kFormatTga, "tga", "tga", "image/tga");
                    info.SetSize(w, h);
                    return true;
                }
            }
        }
        else if (colorMapType == 1) {  // 256 entry palette
            if (imageType == 1 || imageType == 9) {
                info = ImageInfo(kFormatTga, "tga", "tga", "image/tga");
                info.SetSize(w, h);
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    inline bool TryPxm(ReadInterface& ri, size_t length, ImageInfo& info) {
        int index = 0;
        const unsigned int defaultLength = 256;
        // Clamp the header read to the actual file length: files smaller
        // than the default 256-byte header would trip ReadBuffer's bounds
        // assert (and read out of bounds in release builds).
        size_t bufLen = (std::min)((size_t)defaultLength, length);
        if (bufLen < 11) return false;      // too small to hold "Px\nw h\n"
        Buffer buf = ri.ReadBuffer((off_t)0, bufLen);
        unsigned char ch;
        while (index < static_cast<int>(buf.Size()) && (ch = buf.ReadU8((off_t)index))) {
            if (ch == '#') {
                index++;
                // Discard the rest of the line
                while (index < static_cast<int>(buf.Size()) &&
                       (ch = buf.ReadU8((off_t)index)) && ch != '\n')
                    index++;
            }
            else if (std::isspace(static_cast<unsigned char>(ch))) {
                // Skip whitespace (space, tab, newline, etc.)
                index++;
                continue;
            }
            else {
                // A valid character is found; put it back and stop skipping
                break;
            }
        }
        if (index + 2 > static_cast<int>(buf.Size())) {
            return false;
        }
        auto buffer = buf.ReadString((off_t)index, 2);
        index += 3;
        if (!buffer.size()) {
            return false;
        }
        if (buffer.compare(0, 2, "P1") != 0 &&
            buffer.compare(0, 2, "P2") != 0 &&
            buffer.compare(0, 2, "P3") != 0 &&
            buffer.compare(0, 2, "P4") != 0 &&
            buffer.compare(0, 2, "P5") != 0 &&
            buffer.compare(0, 2, "P6") != 0)
        {
            return false;
        }
        int width = 0;
        int height = 0;
        if (index + 8 > static_cast<int>(buf.Size())) {
            return false;
        }
        std::string sizeStr = buf.ReadString(index, 8);
        index += 8;
        sscanf(sizeStr.c_str(), "%d %d", &width, &height);
        if (!buffer.compare(0, 2, "P1") || !buffer.compare(0, 2, "P4"))
        {

            if (width <= 0 || height <= 0) {
                return false;
            }
            info = ImageInfo(kFormatPbm, "pbm", "pbm", "image/pbm");
            info.SetSize(width, height, 1);
        }
        else if (!buffer.compare(0, 2, "P2") || !buffer.compare(0, 2, "P5"))
        {

            if (width <= 0 || height <= 0) {
                return false;
            }
            info = ImageInfo(kFormatPgm, "pgm", "pgm", "image/pgm");
            info.SetSize(width, height, 1);
        }
        else if (!buffer.compare(0, 2, "P3") || !buffer.compare(0, 2, "P6"))
        {

            if (width <= 0 || height <= 0) {
                return false;
            }
            info = ImageInfo(kFormatPpm, "ppm", "ppm", "image/ppm");
            info.SetSize(width, height, 3);
        }
        else
        {
            return false;
        }
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    inline bool TryXxm(ReadInterface& ri, size_t length, ImageInfo& info) {
        // Scan a generous header window: XBM files may carry long comment
        // banners before the #define lines.  Still clamped to the file
        // length (see TryPxm) so small files never read out of bounds.
        const unsigned int defaultLength = 4096;
        size_t bufLen = (std::min)((size_t)defaultLength, length);
        auto buffer = ri.ReadBuffer((off_t)0, bufLen);
        // Use buffer as string, length is the size (maybe buffer.size() is enough)
        // We'll work with buffer.c_str() up to length.
        // First check XBM
        std::string bytesString = buffer.ReadString(0, bufLen);
        std::istringstream iss(bytesString);
        std::string line;
        int foundW = -1, foundH = -1;
        while (std::getline(iss, line)) {
            // skip leading whitespace
            size_t pos = line.find_first_not_of(" \t");
            if (pos == std::string::npos) continue;
            if (line[pos] != '#') continue;
            // check for #define
            if (line.substr(pos, 7) != "#define") continue;
            // parse macro name and value
            size_t nameStart = pos + 7;
            nameStart = line.find_first_not_of(" \t", nameStart);
            if (nameStart == std::string::npos) continue;
            size_t nameEnd = line.find_first_of(" \t", nameStart);
            if (nameEnd == std::string::npos) continue;
            std::string macro = line.substr(nameStart, nameEnd - nameStart);
            // value starts after whitespace
            size_t valStart = line.find_first_not_of(" \t", nameEnd);
            if (valStart == std::string::npos) continue;
            std::string valStr = line.substr(valStart);
            // remove trailing comments? simple: stop at first space or comment
            // but we can just parse integer
            int val = 0;
            try {
                // base 0: accept decimal as well as 0x-prefixed hex values
                // (machine-generated XBM occasionally emits hex dims).
                val = std::stoi(valStr, nullptr, 0);
            }
            catch (...) { continue; }
            // check macro name ending with "width" or "height"
            if (macro.size() >= 5 && macro.substr(macro.size() - 5) == "width") {
                foundW = val;
            }
            else if (macro.size() >= 6 && macro.substr(macro.size() - 6) == "height") {
                foundH = val;
            }
        }
        if (foundW > 0 && foundH > 0) {
            info = ImageInfo(kFormatXbm, "xbm", "xbm", "image/xbm");
            info.SetSize(foundW, foundH, 1);
            return true;
        }
        // Check XPM
        // Look for first string literal
        const char* ptr = bytesString.c_str();
        size_t len = bufLen;
        size_t i = 0;
        unsigned int w, h;
        // Find first double quote
        while (i < len && ptr[i] != '"') ++i;
        if (i >= len) return false;
        ++i; // skip opening quote
        size_t start = i;
        // Find closing quote (not escaped)
        while (i < len && ptr[i] != '"') ++i;
        if (i >= len) return false;
        std::string firstLine(ptr + start, i - start);
        // Now parse four integers: width, height, numColors, charsPerPixel
        std::istringstream iss2(firstLine);
        int nc, cpp; // chars per pixel
        if (iss2 >> w >> h >> nc >> cpp) {
            // cpp is usually 1, but we ignore it
            // Need also check that the file contains array of strings? Not necessary.
            info = ImageInfo(kFormatXpm, "xpm", "xpm", "image/xpm");
            info.SetSize(w, h, cpp);
            return true;
        }
        return false;
    }
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // SVG: XML vector graphics. Claimed when a "<svg" tag appears within the
    // first bytes (optionally after an XML declaration, DOCTYPE or comments).
    // Dimensions come from the width/height attributes, falling back to the
    // viewBox; relative units (percent) leave them 0 — the format is still
    // claimed and nanosvg reports the real size at decode time.
    inline bool TrySvg(ReadInterface& ri, size_t length, ImageInfo& info) {
        const unsigned int defaultLength = 4096;
        size_t bufLen = (std::min)((size_t)defaultLength, length);
        if (bufLen < 4) return false;
        Buffer buf = ri.ReadBuffer((off_t)0, bufLen);
        std::string head = buf.ReadString(0, bufLen);
        std::string lower;
        lower.resize(head.size());
        std::transform(head.begin(), head.end(), lower.begin(),
                       [](unsigned char c) { return (char)::tolower(c); });
        size_t svgPos = lower.find("<svg");
        if (svgPos == std::string::npos) return false;

        size_t tagEnd = head.find('>', svgPos);
        if (tagEnd == std::string::npos) tagEnd = head.size();
        std::string tag = head.substr(svgPos, tagEnd - svgPos);

        // Numeric prefix of an attribute value; -1 = absent or relative (%).
        auto parseAttr = [&tag](const char* name) -> double {
            size_t p = tag.find(name);
            if (p == std::string::npos) return -1.0;
            p = tag.find('=', p);
            if (p == std::string::npos) return -1.0;
            p = tag.find('"', p);
            if (p == std::string::npos) return -1.0;
            char* end = nullptr;
            double v = strtod(tag.c_str() + p + 1, &end);
            if (end == tag.c_str() + p + 1) return -1.0;
            if (*end == '%') return -1.0;
            return v;
        };

        int width = 0, height = 0;
        double w = parseAttr("width");
        double h = parseAttr("height");
        if (w > 0 && h > 0) {
            width = static_cast<int>(w);
            height = static_cast<int>(h);
        } else {
            size_t p = lower.find("viewbox", svgPos);
            if (p != std::string::npos && p < tagEnd) {
                double vx = 0, vy = 0, vw = 0, vh = 0;
                if (sscanf(head.c_str() + p, "viewBox = %lf %lf %lf %lf", &vx, &vy, &vw, &vh) == 4 ||
                    sscanf(head.c_str() + p, "viewBox=%lf %lf %lf %lf", &vx, &vy, &vw, &vh) == 4) {
                    if (vw > 0 && vh > 0) {
                        width = static_cast<int>(vw);
                        height = static_cast<int>(vh);
                    }
                }
            }
        }

        info = ImageInfo(kFormatSvg, "svg", "svg", "image/svg+xml");
        info.SetSize(width, height, 4);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline Format GuessFormatFromFileExtension(const std::string& filename) {
        size_t lastSlash = filename.find_last_of("/\\");
        size_t lastDot = filename.find_last_of('.');
        if (lastDot == std::string::npos ||
            (lastSlash != std::string::npos && lastDot < lastSlash)) {
            return kFormatUnknown;
        }
        std::string ext = filename.substr(lastDot + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (ext == "tif" || ext == "tiff") {
            return kFormatTiff;
        }
        if (ext == "raw" || ext == "arw" || ext == "cr2" || ext == "cr3" ||
            ext == "dng" || ext == "nef" || ext == "orf" || ext == "rw2" ||
            ext == "srw" || ext == "pef" || ext == "raf" || ext == "crw") {
            return kFormatRaw;
        }
        if (ext == "hdr") {
            return kFormatHdr;
        }
        return kFormatUnknown;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // -----------------------------------------------------------------------------
    // Main heuristic guessing function.
    // Tries common formats and checks if the data size matches a known resolution.
    // -----------------------------------------------------------------------------
    inline bool TryRaw(ReadInterface& ri, size_t length, ImageInfo& info) {
    if (length < 8) return false;
    auto buffer = ri.ReadBuffer(0, 8);

    // TIFF-based RAW (CR2, NEF, DNG, ARW, ORF, etc.) — same header as TIFF.
    // Distinguish from plain TIFF by checking IFD0 for camera-specific tags:
    // Make (271), Model (272), or MakerNote (0x927C).
    const bool littleEndian = buffer.Cmp(0, 2, "II");
    const bool bigEndian = buffer.Cmp(0, 2, "MM");
    if (littleEndian || bigEndian) {
        bool swapEndian = bigEndian;
        if (buffer.ReadInt<uint16_t>(2, swapEndian) != 0x2A)
            return false;
        auto offset = buffer.ReadInt<uint32_t>(4, swapEndian);
        if (uint64_t(length) >= uint64_t(offset) + 2) {
            buffer = ri.ReadBuffer(offset, 2);
            auto numEntry = buffer.ReadInt<uint16_t>(0, swapEndian);
            offset += 2;
            for (uint16_t i = 0; i < numEntry; ++i, offset += 12) {
                if (uint64_t(length) < uint64_t(offset) + 12) break;
                buffer = ri.ReadBuffer(offset, 12);
                auto tag = buffer.ReadInt<uint16_t>(0, swapEndian);
                // Make (271), Model (272), MakerNote (37500)
                if (tag == 271 || tag == 272 || tag == 0x927C) {
                    info = ImageInfo(kFormatRaw, "raw", "raw", "image/x-raw");
                    info.SetSize(-1, -1);
                    return true;
                }
            }
        }
        // TIFF header matched but no camera tags — not a RAW file
        return false;
    }

    // MRW (Minolta raw)
    if (buffer.Cmp(0, 4, "\x00MRM")) {
        info = ImageInfo(kFormatRaw, "raw", "raw", "image/x-raw");
        info.SetSize(-1, -1);
        return true;
    }

    // RAF (Fujifilm raw)
    if (buffer.Cmp(0, 8, "FUJIFILM")) {
        info = ImageInfo(kFormatRaw, "raw", "raw", "image/x-raw");
        info.SetSize(-1, -1);
        return true;
    }

    return false;
}

inline bool TryImg(ReadInterface& ri, size_t length, ImageInfo& info) {
    // Format specification: name, required alignment, and function to compute
    // expected data size from width and height.
    struct FormatSpec {
        const char* name;
        Format format;
        double factor;
        int align;          // width and height must be multiples of this
        size_t(*CalcSize)(int w, int h);
    };

    // -------------------------------------------------------------------------
    // Size calculators for different formats (bytes per frame)
    // -------------------------------------------------------------------------
    // RGBA: 4 bytes per pixel
    auto rgbaSize = [](int w, int h) -> size_t { return w * h * 4; };
    // RGB24: 3 bytes per pixel
    auto rgb24Size = [](int w, int h) -> size_t { return w * h * 3; };
    // NV12: Y plane (w*h) + interleaved UV plane (w*h/2) -> total 1.5 * w*h
    auto nv12Size = [](int w, int h) -> size_t { return w * h * 3 / 2; };
    // P010: 10‑bit YUV 4:2:0 stored in 16‑bit words (little endian).
    // Y plane: w*h*2, UV plane: (w/2)*(h/2)*2*2 = w*h/2*2 = w*h? Wait: recalc properly.
    //   For P010 each sample is 2 bytes. Y plane => w * h * 2.
    //   UV plane: (w/2)*(h/2) samples each of U and V, each sample 2 bytes => (w/2)*(h/2)*2*2 = w*h.
    //   Total = w*h*2 + w*h = 3 * w * h.
    auto p010Size = [](int w, int h) -> size_t { return w * h * 3; };
    // I420: planar YUV 4:2:0, Y = w*h, U = w/2*h/2, V = w/2*h/2 => total 1.5*w*h
    auto i420Size = [](int w, int h) -> size_t { return w * h * 3 / 2; };
    // YUYV / YUY2: 2 bytes per pixel (packed YUYV)
    auto yuyvSize = [](int w, int h) -> size_t { return w * h * 2; };

    // List of supported formats
    const std::vector<FormatSpec> formats = {
        {"nv12",kFormatNv12,1.5, 2, nv12Size},   // width and height must be even
        {"p010",kFormatP010,3.0, 2, p010Size},   // 10‑bit, requires even dimensions
        {"yuy2",kFormatYuy2,2.0, 2, yuyvSize},
        {"yuyv",kFormatYuyv,2.0, 2, yuyvSize},     // often requires even width
        {"rgba",kFormatRgba,4.0, 1, rgbaSize},
        {"rgb24",kFormatRgb24,3.0, 1, rgb24Size},
        {"i420",kFormatI420,1.5, 2, i420Size}
    };

    // For each format, try to find a matching common resolution
    for (const auto& fmt : formats) {
        // Quick length check: data must be at least the size of one pixel (avoid division by zero)
        if (length == 0) continue;

        // For planar formats the total pixel count is not necessarily integer
        // but we can compute the expected pixel count from length only if we know the format.
        // Instead we iterate over a set of plausible resolutions and check if the
        // computed size matches the given length.
        // This is more efficient than solving for w/h with unknown aspect ratio.
        // We try a set of common resolutions (width, height) that satisfy alignment.
        // For performance we use a small fixed list, but we also accept any dimensions
        // if the format‑specific size matches length AND width/height are reasonable.

        // First try common resolutions
        for (const auto& res : std::vector<std::pair<int, int>>{
            {1920,1080},{1280,720},{640,480},{720,480},
            {3840,2160},{854,480}, 
            {720,576}, {1024,768}, {1280,1024}, {1600,1200},
            {2560,1440}, {3840,1600}, {4096,2160} }) {
            int w = res.first;
            int h = res.second;
            if ((w % fmt.align == 0) && (h % fmt.align == 0)) {
                if (fmt.CalcSize(w, h) == length) {
                    info = ImageInfo(fmt.format, (const char*)fmt.name, (const char*)fmt.name, (const char*)fmt.name);
                    info.SetSize(w, h);
                    return true;
                }
            }
        }

        // If common resolutions fail, try a more general heuristic:
        // compute total pixels = length / avgBytesPerPixel.
        // For planar formats like NV12 the bytes per pixel is not constant,
        // but we can invert the calculation: assume the format and try to deduce w/h.
        // Here we brute‑force possible widths (multiples of alignment) within a limit.
        // To keep performance acceptable, we limit the search range.
        if (fmt.align > 0) {
            // For simplicity, we only try widths that are multiples of align
            // and within a plausible range (e.g., 16 to 4096)
            for (int w = 16; w <= 4096; w += fmt.align) {
                // For formats where the size is linear in w*h, we can compute expected height
                // Example: RGBA => size = 4 * w * h => h = size / (4*w). Must be integer.
                // For formats with constant bytes per pixel (rgba, rgb24, yuyv) this works.
                // For NV12 and P010 the relationship is still linear: size = w*h * factor.
                // So we can solve: h = size / (w * factor). Check if integer.
                double factor = fmt.factor;
                size_t numerator = length;
                if (numerator % static_cast<size_t>(w) != 0) continue;
                size_t wh = numerator / static_cast<size_t>(w);   // = w*h * factor / w = h * factor
                if (wh % static_cast<size_t>(factor) != 0) continue;
                int h = static_cast<int>(wh / factor);
                if (h < 16 || h > 4096) continue;
                // Check that width*height exactly matches the expected pixel count
                if (fmt.CalcSize(w, h) == length) {
                    info = ImageInfo(fmt.format, (const char*)fmt.name,
                        (const char*)fmt.name, (const char*)fmt.name);
                    info.SetSize(w, h);
                    return true;
                }
            }
        }
    }
    // No format matched
    return false;
}
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    enum DetectorIndex {
        kDetectorIndexAvifHeic = 0,
        kDetectorIndexBmp,
        kDetectorIndexCurIco,
        kDetectorIndexDds,
        kDetectorIndexGif,
        kDetectorIndexHdr,
        kDetectorIndexIcns,
        kDetectorIndexJpeg2000CodeStream,
        kDetectorIndexJpeg2000,
        kDetectorIndexJpg,
        kDetectorIndexKtx,
        kDetectorIndexPng,
        kDetectorIndexPsd,
        kDetectorIndexQoi,
        kDetectorIndexTiff,
        kDetectorIndexWebp,
        kDetectorIndexTga,
        kDetectorIndexPpm,
        kDetectorIndexPgm,
        kDetectorIndexPbm,
        kDetectorIndexXpm,
        kDetectorIndexXbm,
        kDetectorIndexRgba,
        kDetectorIndexRgb24,
        kDetectorIndexNv12,
        kDetectorIndexP010,
        kDetectorIndexI420,
        kDetectorIndexYuy2,
        kDetectorIndexYuyv,
        kDetectorIndexRaw,
        kDetectorIndexSvg,
        //
        DETECTOR_COUNT
    };

    using Detector = bool (*)(ReadInterface& ri, size_t length, ImageInfo& info);

    template <typename T, size_t N>
    inline constexpr size_t countof(T(&)[N]) noexcept {
        return N;
    }

    struct DetectorInfo {
        Format format;
        DetectorIndex index;
        Detector detect;
    };

    template <size_t N, int I = N - 1>
    struct check_format_order_ {
        static constexpr bool check(const DetectorInfo(&dl)[N]) {
            return (dl[I].format == static_cast<Format>(I + 1)) && check_format_order_<N, I - 1>::check(dl);
        }
    };

    template <size_t N>
    struct check_format_order_<N, 0> {
        static constexpr bool check(const DetectorInfo(&dl)[N]) { return dl[0].format == static_cast<Format>(0 + 1); }
    };

    template <size_t N>
    constexpr bool CheckFormatOrder(const DetectorInfo(&dl)[N]) {
        return check_format_order_<N>::check(dl);
    }

    inline ImageInfo Parse(ReadInterface& ri,                               //
        Format mostLikelyFormat,                       //
        const std::vector<Format>& likelyFormats = {},  //
        bool mustBeOneOfLikelyFormats = false) {    //
        size_t length = ri.length();

        constexpr DetectorInfo dl[] = {
            {kFormatAvif,           kDetectorIndexAvifHeic,            TryAvifHeic},
            { kFormatBmp,                kDetectorIndexBmp,                  TryBmp},
            { kFormatCur,             kDetectorIndexCurIco,              TryCurIco},
            { kFormatDds,                kDetectorIndexDds,                  TryDds},
            { kFormatGif,                kDetectorIndexGif,                  TryGif},
            { kFormatHdr,                kDetectorIndexHdr,                  TryHdr},
            {kFormatHeic,           kDetectorIndexAvifHeic,            TryAvifHeic},
            {kFormatIcns,               kDetectorIndexIcns,                 TryIcns},
            { kFormatIco,             kDetectorIndexCurIco,              TryCurIco},
            { kFormatJ2k, kDetectorIndexJpeg2000CodeStream, TryJpeg2000CodeStream},
            { kFormatJp2,           kDetectorIndexJpeg2000,             TryJpeg2000},
            { kFormatJph,           kDetectorIndexJpeg2000,             TryJpeg2000},
            { kFormatJpx,           kDetectorIndexJpeg2000,             TryJpeg2000},
            {kFormatJpeg,                kDetectorIndexJpg,                  TryJpg},
            { kFormatKtx,                kDetectorIndexKtx,                  TryKtx},
            { kFormatPng,                kDetectorIndexPng,                  TryPng},
            { kFormatPsd,                kDetectorIndexPsd,                  TryPsd},
            { kFormatQoi,                kDetectorIndexQoi,                  TryQoi},
            { kFormatRaw,              kDetectorIndexRaw,                 TryRaw},
            {kFormatTiff,               kDetectorIndexTiff,                 TryTiff},
            {kFormatWebp,               kDetectorIndexWebp,                 TryWebp},
            { kFormatTga,                kDetectorIndexTga,                  TryTga},
            { kFormatPpm,                kDetectorIndexPpm,                  TryPxm},
            { kFormatPgm,                kDetectorIndexPgm,                  TryPxm},
            { kFormatPbm,                kDetectorIndexPbm,                  TryPxm},
            { kFormatXpm,                kDetectorIndexXpm,                  TryXxm},
            { kFormatXbm,                kDetectorIndexXbm,                  TryXxm},
            { kFormatRgba,                kDetectorIndexRgba,                  TryImg},
            { kFormatRgb24,                kDetectorIndexRgb24,                  TryImg},
            { kFormatNv12,                kDetectorIndexNv12,                  TryImg},
            { kFormatP010,                kDetectorIndexP010,                  TryImg},
            { kFormatI420,                kDetectorIndexI420,                  TryImg},
            { kFormatYuy2,                kDetectorIndexYuy2,                  TryImg},
            { kFormatYuyv,                kDetectorIndexYuyv,                  TryImg},
            { kFormatSvg,                kDetectorIndexSvg,                  TrySvg}
        };
        static_assert(FORMAT_COUNT == countof(dl), "FORMAT_COUNT != countof(dl)");
        static_assert(CheckFormatOrder(dl), "Format order is incorrect");

        bool tried[DETECTOR_COUNT] = { false };

        ImageInfo info;

        if (mostLikelyFormat != Format::kFormatUnknown) {
            auto detector = dl[mostLikelyFormat - 1];
            if (detector.detect(ri, length, info)  //
                && (!mustBeOneOfLikelyFormats || info.GetFormat() == mostLikelyFormat)) {
                return info;
            }
            tried[detector.index] = true;
        }

        for (auto format : likelyFormats) {
            if (format == Format::kFormatUnknown) {
                continue;
            }
            auto detector = dl[format - 1];
            if (tried[detector.index]) {
                continue;
            }
            if (detector.detect(ri, length, info)  //
                && (!mustBeOneOfLikelyFormats || info.GetFormat() == format)) {
                return info;
            }
            tried[detector.index] = true;
        }

        if (mustBeOneOfLikelyFormats) {
            return ImageInfo(kUnrecognizedFormat);
        }

        for (auto& detector : dl) {
            if (tried[detector.index]) {
                continue;
            }
            if (detector.detect(ri, length, info)) {
                return info;
            }
            tried[detector.index] = true;
        }

        return ImageInfo(kUnrecognizedFormat);
    }

    inline ImageInfo Parse(ReadInterface& ri,                               //
        const std::vector<Format>& likelyFormats = {},  //
        bool mustBeOneOfLikelyFormats = false) {    //
        return Parse(ri, Format::kFormatUnknown, likelyFormats, mustBeOneOfLikelyFormats);
    }

    template <typename ReaderType, typename InputType>
    inline ImageInfo Parse(const InputType& input,                          //
        Format mostLikelyFormat,                       //
        const std::vector<Format>& likelyFormats = {},  //
        bool mustBeOneOfLikelyFormats = false) {    //
        ReaderType reader(input);
        size_t length = reader.Size();
        ReadFunc read_func = [&reader](void* buf, off_t offset, size_t size) { reader.Read(buf, offset, size); };
        ReadInterface ri(read_func, length);
        return Parse(ri, mostLikelyFormat, likelyFormats, mustBeOneOfLikelyFormats);
    }

    template <typename ReaderType, typename InputType>
    inline ImageInfo Parse(const InputType& input,                          //
        const std::vector<Format>& likelyFormats = {},  //
        bool mustBeOneOfLikelyFormats = false) {    //
        return Parse<ReaderType>(input, Format::kFormatUnknown, likelyFormats, mustBeOneOfLikelyFormats);
    }

}  // namespace imageinfo

#ifdef __clang__
#pragma clang diagnostic pop
#endif

#endif  // IMAGEINFO_IMAGEINFO_H
