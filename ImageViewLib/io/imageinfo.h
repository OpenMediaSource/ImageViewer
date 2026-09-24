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

        inline size_t size() {
            if (file_ != nullptr) {
                fseek(file_, 0, SEEK_END);
                return ftell(file_);
            }
            else {
                return 0;
            }
        }

        inline void read(void* buf, off_t offset, size_t size) {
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

        inline size_t size() {
            if (file_.is_open()) {
                file_.seekg(0, std::ios::end);
                return (size_t)file_.tellg();
            }
            else {
                return 0;
            }
        }

        inline void read(void* buf, off_t offset, size_t size) {
            file_.seekg(offset, std::ios::beg);
            file_.read((char*)buf, (std::streamsize)size);
        }

    private:
        std::ifstream file_;
    };

    class FileStreamReader {
    public:
        explicit FileStreamReader(std::ifstream& file) : file_(file) {}

        inline size_t size() {
            if (file_.is_open()) {
                file_.seekg(0, std::ios::end);
                return (size_t)file_.tellg();
            }
            else {
                return 0;
            }
        }

        inline void read(void* buf, off_t offset, size_t size) {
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

        inline size_t size() const {
            if (file_ != nullptr) {
                return AAsset_getLength(file_);
            }
            else {
                return 0;
            }
        }

        inline void read(void* buf, off_t offset, size_t size) {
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

        inline size_t size() const { return data_.length; }

        inline void read(void* buf, off_t offset, size_t size) const {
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

        inline const uint8_t* data() const { return data_.get(); }

        inline uint8_t* data() { return data_.get(); }

        inline size_t size() const { return size_; }

        inline uint8_t& operator[](size_t offset) { return data_.get()[offset]; }

        inline uint8_t operator[](size_t offset) const { return data_.get()[offset]; }

    public:
        inline uint8_t read_u8(off_t offset) { return read_int<uint8_t>(offset, false); }

        inline int8_t read_s8(off_t offset) { return read_int<int8_t>(offset, false); }

        inline uint16_t read_u16_le(off_t offset) { return read_int<uint16_t>(offset, false); }

        inline uint16_t read_u16_be(off_t offset) { return read_int<uint16_t>(offset, true); }

        inline int16_t read_s16_le(off_t offset) { return read_int<int16_t>(offset, false); }

        inline int16_t read_s16_be(off_t offset) { return read_int<int16_t>(offset, true); }

        inline uint32_t read_u32_le(off_t offset) { return read_int<uint32_t>(offset, false); }

        inline uint32_t read_u32_be(off_t offset) { return read_int<uint32_t>(offset, true); }

        inline int32_t read_s32_le(off_t offset) { return read_int<int32_t>(offset, false); }

        inline int32_t read_s32_be(off_t offset) { return read_int<int32_t>(offset, true); }

        inline uint64_t read_u64_le(off_t offset) { return read_int<uint64_t>(offset, false); }

        inline uint64_t read_u64_be(off_t offset) { return read_int<uint64_t>(offset, true); }

        inline int64_t read_s64_le(off_t offset) { return read_int<int64_t>(offset, false); }

        inline int64_t read_s64_be(off_t offset) { return read_int<int64_t>(offset, true); }

        template <typename T>
        inline T read_int(off_t offset, bool swap_endian = false) {
            T val = *((T*)(data() + offset));
            return swap_endian ? swap_e<T>(val) : val;
        }

        inline std::string read_string(off_t offset, size_t size) { return std::string((char*)data() + offset, size); }

        inline std::string to_string() { return std::string((char*)data(), size()); }

        inline bool cmp(off_t offset, size_t size, const void* buf) {
            if (offset < 0 || (size_t)offset + size > size_) return false;
            return memcmp(data() + offset, buf, size) == 0;
        }

        inline bool cmp_any_of(off_t offset, size_t size, const std::initializer_list<const void*>& bufs) {
            return std::any_of(bufs.begin(), bufs.end(),
                [this, offset, size](const void* buf) { return memcmp(data() + offset, buf, size) == 0; });
        }

    private:
        template <typename T>
        static inline T swap_e(T u) {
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
            read(header_cache_.data(), 0, header_cache_.size());
#endif
        }

        inline Buffer read_buffer(off_t offset, size_t size) {
            assert(offset >= 0);
            assert(offset + size <= length_);
            Buffer buffer(size);
#ifndef II_DISABLE_HEADER_CACHE
            if (offset + size <= header_cache_.size()) {
                memcpy(buffer.data(), header_cache_.data() + offset, size);
            }
            else if (offset < header_cache_.size() && header_cache_.size() - offset >= (II_HEADER_CACHE_SIZE / 4)) {
                size_t head = header_cache_.size() - offset;
                memcpy(buffer.data(), header_cache_.data() + offset, head);
                read(buffer.data() + head, offset + (off_t)head, size - head);
            }
            else {
                read(buffer.data(), offset, size);
            }
#else
            read(buffer.data(), offset, size);
#endif
            return buffer;
        }

        inline size_t length() const { return length_; }

    private:
        inline void read(void* buf, off_t offset, size_t size) { read_func_(buf, offset, size); }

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
        ImageInfo(Format format, const char* ext, const char* full_ext, const char* mimetype)
            : format_(format), ext_(ext), full_ext_(full_ext), mimetype_(mimetype) {
        }

    public:
        inline void set_size(const ImageSize& size) { size_ = size; }

        inline void set_size(int64_t width, int64_t height) { size_ = ImageSize(width, height); }

        inline void set_size(int64_t width, int64_t height, int channels) { size_ = ImageSize(width, height);channels_ = channels; }

        inline void set_entry_sizes(const EntrySizes& entry_sizes) { entry_sizes_ = entry_sizes; }

        inline void add_entry_size(const ImageSize& size) { entry_sizes_.emplace_back(size); }

        inline void add_entry_size(int64_t width, int64_t height) { entry_sizes_.emplace_back(width, height); }

    public:
        inline explicit operator bool() const { return error_ == kNoError; }

        inline bool ok() const { return error_ == kNoError; }

        inline Error error() const { return error_; }

        inline const char* error_msg() const {
            switch (error_) {
            case kNoError:
                return "No error";
            case kUnrecognizedFormat:
                return "Unrecognized format";
            default:
                return "Unknown error";
            }
        }

        inline Format format() const { return format_; }

        inline int64_t channels() const { return channels_; }

        inline const char* ext() const { return ext_; }

        inline const char* full_ext() const { return full_ext_; }

        inline const char* mimetype() const { return mimetype_; }

        inline const ImageSize& size() const { return size_; }

        inline const EntrySizes& entry_sizes() const { return entry_sizes_; }

    private:
        Format format_ = kFormatUnknown;
        const char* ext_ = "";
        const char* full_ext_ = "";
        const char* mimetype_ = "";
        ImageSize size_;
        int64_t channels_ = 0;
        EntrySizes entry_sizes_;
        Error error_ = kNoError;
    };

    inline bool is_numeric(const std::string& str) {
        return !str.empty() && std::all_of(str.begin(), str.end(), ::isdigit);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://nokiatech.github.io/heif/technical.html
    // https://www.jianshu.com/p/b016d10a087d
    // https://github.com/ksvc/MediaParser
    inline bool try_avif_heic(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 4) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 4);
        uint32_t ftyp_box_length = buffer.read_u32_be(0);
        if (uint64_t(length) < uint64_t(ftyp_box_length) + 12) {
            return false;
        }
        buffer = ri.read_buffer(0, ftyp_box_length + 12);
        if (!buffer.cmp(4, 4, "ftyp")) {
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
        if (!buffer.cmp_any_of(8, 4, { "avif", "avis", "mif1", "msf1", "heic", "heix", "hevc", "hevx" })) {
            return false;
        }

        if (ftyp_box_length < 16 || (ftyp_box_length - 16) % 4 != 0) {
            return false;
        }
        uint32_t compatible_brand_size = (ftyp_box_length - 16) / 4;
        std::unordered_set<std::string> compatible_brands;
        for (uint32_t i = 0; i < compatible_brand_size; ++i) {
            compatible_brands.insert(buffer.read_string(16 + i * 4, 4));
        }

        Format format;
        const char* ext;
        const char* full_ext;
        const char* mimetype;
        if (compatible_brands.find("avif") != compatible_brands.end() || buffer.cmp(8, 4, "avif")) {
            format = kFormatAvif;
            ext = "avif";
            full_ext = "avif";
            mimetype = "image/avif";
        }
        else if (compatible_brands.find("heic") != compatible_brands.end() || buffer.cmp(8, 4, "heic")) {
            format = kFormatHeic;
            ext = "heic";
            full_ext = "heic";
            mimetype = "image/heic";
        }
        else {
            return false;
        }

        if (!buffer.cmp(ftyp_box_length + 4, 4, "meta")) {
            return false;
        }

        uint32_t meta_length = buffer.read_u32_be(ftyp_box_length);

        if (uint64_t(length) < uint64_t(ftyp_box_length) + 12 + uint64_t(meta_length)) {
            return false;
        }

        buffer = ri.read_buffer(ftyp_box_length + 12, meta_length);

        off_t offset = 0;
        off_t end = meta_length;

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
        uint16_t pitm_id = 0;
        std::unordered_map<uint16_t, std::unordered_set<uint8_t>> ipma_map;
        off_t ipco_start = 0;
        off_t ipco_end = 0;
        uint8_t ipco_child_index = 1;
        std::unordered_map<uint8_t, ImageSize> ispe_map;
        std::unordered_map<uint8_t, uint8_t> irot_map;
        while (offset < end) {
            if (offset + 8 > end) {
                break;
            }
            uint32_t box_size = buffer.read_u32_be(offset);
            if (box_size < 8 || uint64_t(offset) + uint64_t(box_size) > uint64_t(end)) {
                break;
            }
            if (buffer.cmp(offset + 4, 4, "pitm")) {
                if (box_size < 14) {
                    return false;
                }
                pitm_id = buffer.read_u16_be(offset + 12);
                offset += box_size;
            }
            else if (buffer.cmp(offset + 4, 4, "ipma")) {
                if (box_size < 16) {
                    return false;
                }
                uint16_t entry_count = buffer.read_u16_be(offset + 14);
                off_t t = offset + 16;
                for (uint16_t i = 0; i < entry_count; ++i) {
                    if (t + 2 > offset + box_size) {
                        return false;
                    }
                    uint16_t item_id = buffer.read_u16_be(t);
                    t += 2;
                    if (t + 1 > offset + box_size) {
                        return false;
                    }
                    uint8_t index_count = buffer.read_u8(t);
                    t += 1;
                    if (t + index_count > offset + box_size) {
                        return false;
                    }
                    std::unordered_set<uint8_t> indices;
                    for (uint8_t j = 0; j < index_count; ++j, ++t) {
                        auto index = buffer.read_u8(t) & 0x0F;
                        indices.insert(index);
                    }
                    ipma_map[item_id] = indices;
                }
                offset += box_size;
            }
            else if (buffer.cmp(offset + 4, 4, "iprp")) {
                offset += 8;
            }
            else if (buffer.cmp(offset + 4, 4, "ipco")) {
                ipco_start = offset;
                ipco_end = offset + box_size;
                offset += 8;
            }
            else if (buffer.cmp(offset + 4, 4, "ispe")) {
                if (box_size < 20) {
                    return false;
                }
                auto width = buffer.read_u32_be(offset + 12);
                auto height = buffer.read_u32_be(offset + 16);
                ispe_map[ipco_child_index] = ImageSize(width, height);
                ipco_child_index++;
                offset += box_size;
            }
            else if (buffer.cmp(offset + 4, 4, "irot")) {
                if (box_size < 9) {
                    return false;
                }
                uint8_t irot = buffer.read_u8(offset + 8);
                irot_map[ipco_child_index] = irot;
                ipco_child_index++;
                offset += box_size;
            }
            else {
                if (offset > ipco_start && offset < ipco_end) {
                    ipco_child_index++;
                }
                offset += box_size;
            }
        }

        auto ipma_it = ipma_map.find(pitm_id);
        if (ipma_it == ipma_map.end()) {
            return false;
        }
        auto& indices = ipma_it->second;
        uint8_t irot = 0;
        for (const auto& pair : irot_map) {
            auto index = pair.first;
            if (indices.find(index) != indices.end()) {
                irot = pair.second;
                break;
            }
        }
        for (const auto& pair : ispe_map) {
            auto index = pair.first;
            if (indices.find(index) != indices.end()) {
                auto size = pair.second;
                if (irot == 1 || irot == 3 || irot == 6 || irot == 7) {
                    std::swap(size.width, size.height);
                }
                info = ImageInfo(format, ext, full_ext, mimetype);
                info.set_size(size);
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/bmp/corion.htm
    inline bool try_bmp(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 26) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 26);
        if (!buffer.cmp(0, 2, "BM")) {
            return false;
        }

        info = ImageInfo(kFormatBmp, "bmp", "bmp", "image/bmp");
        // bmp height can be negative, it means flip Y
        info.set_size(                        //
            buffer.read_s32_le(18),           //
            std::abs(buffer.read_s32_le(22))  //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool try_cur_ico(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 6) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 6);

        Format format;
        const char* ext;
        const char* full_ext;
        const char* mimetype;
        if (buffer.cmp(0, 4, "\x00\x00\x01\x00")) {
            format = kFormatIco;
            ext = "ico";
            full_ext = "ico";
            mimetype = "image/ico";
        }
        else if (buffer.cmp(0, 4, "\x00\x00\x02\x00")) {
            format = kFormatCur;
            ext = "cur";
            full_ext = "cur";
            mimetype = "image/cur";
        }
        else {
            return false;
        }

        uint16_t entry_count = buffer.read_u16_le(4);
        if (entry_count == 0) {
            return false;
        }
        const int entry_size = 16;
        off_t entry_total_size = entry_count * entry_size;

        off_t offset = 6;
        if (length < offset + entry_total_size) {
            return false;
        }
        buffer = ri.read_buffer(offset, entry_total_size);
        offset += entry_total_size;

        EntrySizes sizes;

        for (int i = 0; i < entry_count; ++i) {
            uint8_t w1 = buffer.read_u8(i * entry_size);
            uint8_t h1 = buffer.read_u8(i * entry_size + 1);
            int64_t w2 = w1 == 0 ? 256 : w1;
            int64_t h2 = h1 == 0 ? 256 : h1;
            sizes.emplace_back(w2, h2);

            uint32_t bytes = buffer.read_u32_le(i * entry_size + 8);
            offset += bytes;
        }

        if (length < (size_t)offset) {
            return false;
        }

        info = ImageInfo(format, ext, full_ext, mimetype);
        info.set_entry_sizes(sizes);
        info.set_size(sizes.front());
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool try_dds(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 20) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 20);
        if (!buffer.cmp(0, 4, "DDS ")) {
            return false;
        }

        info = ImageInfo(kFormatDds, "dds", "dds", "image/dds");
        info.set_size(               //
            buffer.read_u32_le(16),  //
            buffer.read_u32_le(12)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/gif/corion.htm
    inline bool try_gif(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 10) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 10);
        if (!buffer.cmp_any_of(0, 6, { "GIF87a", "GIF89a" })) {
            return false;
        }

        info = ImageInfo(kFormatGif, "gif", "gif", "image/gif");
        info.set_size(              //
            buffer.read_u16_le(6),  //
            buffer.read_u16_le(8)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // http://paulbourke.net/dataformats/pic/
    inline bool try_hdr(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 6) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 6);
        if (!buffer.cmp_any_of(0, 6, { "#?RGBE", "#?XYZE" })) {
            if (length < 10) {
                return false;
            }
            buffer = ri.read_buffer(0, 10);
            if (!buffer.cmp(0, 10, "#?RADIANCE")) {
                return false;
            }
        }

        const size_t piece = 64;
        std::string header;
        size_t resolution_start = 0;
        std::string resolution;
        off_t offset = 0;
        while (offset < length) {
            buffer = ri.read_buffer(offset, std::min<size_t>(length - offset, piece));
            size_t start_pos = buffer.size() - 1;
            offset += (off_t)buffer.size();
            header += buffer.to_string();
            if (resolution_start == 0) {
                auto pos = header.find("\n\n", start_pos);
                if (pos == std::string::npos) {
                    continue;
                }
                resolution_start = pos + 2;
            }
            auto pos = header.find('\n', resolution_start);
            if (pos != std::string::npos) {
                resolution = header.substr(resolution_start, pos - resolution_start);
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
        auto y_str = resolution.substr(p0 + 1, p1 - p0 - 1);
        auto x_str = resolution.substr(p2 + 1);
        if (!is_numeric(x_str) || !is_numeric(y_str)) {
            return false;
        }
        auto safe_stou32 = [](const std::string& str, uint32_t& result) {
            if (str.empty()) {
                return false;
            }
            result = 0;
            uint32_t limit = std::numeric_limits<uint32_t>::max() / 10;
            uint32_t limit_mod = std::numeric_limits<uint32_t>::max() % 10;
            for (char c : str) {
                if (c < '0' || c > '9') {
                    return false;
                }
                int digit = c - '0';
                if (result > limit || (result == limit && digit > limit_mod)) {
                    return false;
                }
                result = result * 10 + digit;
            }
            return true;
            };
        uint32_t x, y;
        if (!safe_stou32(x_str, x) || !safe_stou32(y_str, y)) {
            return false;
        }
        if (x == 0 || y == 0) {
            return false;
        }
        info = ImageInfo(kFormatHdr, "hdr", "hdr", "image/vnd.radiance");
        info.set_size(x, y);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool try_icns(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 8) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 8);
        uint32_t file_length = buffer.read_u32_be(4);
        if (!buffer.cmp(0, 4, "icns") || file_length != length) {
            return false;
        }

        static const std::unordered_map<std::string, int64_t> size_map = {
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

        int64_t max_size = 0;
        EntrySizes entry_sizes;

        off_t offset = 8;
        while (offset + 8 <= length) {
            buffer = ri.read_buffer(offset, 8);
            auto type = buffer.read_string(0, 4);
            uint32_t entry_size = buffer.read_u32_be(4);
            auto it = size_map.find(type);
            if (it != size_map.end()) {
                int64_t s = it->second;
                entry_sizes.emplace_back(s, s);
                max_size = std::max(max_size, s);
            }
            else {
                return false;
            }
            offset += entry_size;
        }

        info = ImageInfo(kFormatIcns, "icns", "icns", "image/icns");
        info.set_size(max_size, max_size);
        info.set_entry_sizes(entry_sizes);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://docs.fileformat.com/image/jp2/
    // https://docs.fileformat.com/image/jpx/
    inline bool try_jpeg2000_code_stream(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 16) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 16);

        // SOC and SIZ
        if (buffer.cmp(0, 2, "\xFF\x4F") && buffer.cmp(2, 2, "\xFF\x51")) {
            uint16_t siz_length = buffer.read_u16_be(4);
            if (length < siz_length + 4) {
                return false;
            }
            info = ImageInfo(kFormatJ2k, "j2k", "j2k", "image/j2k");
            info.set_size(              //
                buffer.read_u32_be(8),  //
                buffer.read_u32_be(12)  //
            );
            return true;
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://docs.fileformat.com/image/jp2/
    // https://docs.fileformat.com/image/jpx/
    inline bool try_jpeg2000(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 8) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 8);

        if (!buffer.cmp(4, 4, "jP  ")) {
            return false;
        }

        uint32_t signature_length = buffer.read_u32_be(0);
        off_t offset = signature_length;

        if (length < offset + 12) {
            return false;
        }

        buffer = ri.read_buffer(offset, 12);
        if (!buffer.cmp(4, 4, "ftyp")) {
            return false;
        }

        Format format;
        const char* ext;
        const char* full_ext;
        const char* mimetype;
        if (buffer.cmp(8, 4, "jp2 ")) {
            format = kFormatJp2;
            ext = "jp2";
            full_ext = "jp2";
            mimetype = "image/jp2";
        }
        else if (buffer.cmp(8, 4, "jph ")) {
            format = kFormatJph;
            ext = "jph";
            full_ext = "jph";
            mimetype = "image/jph";
        }
        else if (buffer.cmp(8, 4, "jpx ")) {
            format = kFormatJpx;
            ext = "jpx";
            full_ext = "jpx";
            mimetype = "image/jpx";
        }
        else {
            return false;
        }

        uint32_t ftyp_length = buffer.read_u32_be(0);
        offset += ftyp_length;

        while (offset + 24 <= length) {
            buffer = ri.read_buffer(offset, 24);
            if (buffer.cmp(4, 4, "jp2h")) {
                if (buffer.cmp(12, 4, "ihdr")) {
                    info = ImageInfo(format, ext, full_ext, mimetype);
                    info.set_size(               //
                        buffer.read_u32_be(20),  //
                        buffer.read_u32_be(16)   //
                    );
                    return true;
                }
                else {
                    return false;
                }
            }
            uint32_t box_length = buffer.read_u32_be(0);
            offset += box_length;
        }
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/jpeg/corion.htm
    inline bool try_jpg(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 2) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 2);
        if (!buffer.cmp(0, 2, "\xFF\xD8")) {
            return false;
        }

        uint16_t orientation = 1;
        off_t offset = 2;
        while (offset + 9 <= length) {
            buffer = ri.read_buffer(offset, 9);
            uint16_t section_size = buffer.read_u16_be(2);
            if (!buffer.cmp(0, 1, "\xFF")) {
                // skip garbage bytes
                offset += 1;
                continue;
            }

            // 0xFFE1 is application 1 (APP1)
            if (buffer.cmp(0, 2, "\xFF\xE1")) {
                if (offset + section_size + 2 > length) {
                    return false;
                }
                buffer = ri.read_buffer(offset, section_size + 2);
                if (buffer.cmp(4, 5, "Exif\0")) {
                    bool big_endian = !buffer.cmp(10, 1, "I");
                    auto first_ifd_offset = buffer.read_int<uint32_t>(14, big_endian);
                    if (first_ifd_offset < 8 || uint64_t(first_ifd_offset) + 12 > uint64_t(section_size + 2)) {
                        return false;
                    }
                    auto ifd_main_entries_count = buffer.read_int<uint16_t>(first_ifd_offset + 10, big_endian);
                    for (uint16_t i = 0; i < ifd_main_entries_count; ++i) {
                        off_t entry_offset = first_ifd_offset + 12 + (off_t)i * 12;
                        if (entry_offset + 12 > section_size + 2) {
                            return false;
                        }
                        auto tag = buffer.read_int<uint16_t>(entry_offset, big_endian);
                        if (tag == 274) {  // Orientation Tag
                            orientation = buffer.read_int<uint16_t>(entry_offset + 8, big_endian);
                        }
                    }
                }
                offset += section_size + 2;
                continue;
            }

            // 0xFFC0 is baseline standard (SOF0)
            // 0xFFC1 is baseline optimized (SOF1)
            // 0xFFC2 is progressive (SOF2)
            if (buffer.cmp_any_of(0, 2, { "\xFF\xC0", "\xFF\xC1", "\xFF\xC2" })) {
                info = ImageInfo(kFormatJpeg, "jpg", "jpeg", "image/jpeg");
                ImageSize size(buffer.read_u16_be(7), buffer.read_u16_be(5));
                if (orientation == 5 || orientation == 6 || orientation == 7 || orientation == 8) {
                    std::swap(size.width, size.height);
                }
                info.set_size(size);
                return true;
            }
            offset += section_size + 2;
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.khronos.org/registry/KTX/specs/1.0/ktxspec_v1.html
    inline bool try_ktx(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 44) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 44);
        if (!buffer.cmp(0, 12, "\xABKTX 11\xBB\r\n\x1A\n")) {
            return false;
        }

        info = ImageInfo(kFormatKtx, "ktx", "ktx", "image/ktx");
        info.set_size(               //
            buffer.read_u32_le(36),  //
            buffer.read_u32_le(40)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/png/corion.htm
    inline bool try_png(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 24) {
            return false;
        }

        auto buffer = ri.read_buffer(0, std::min<size_t>(length, 40));
        if (!buffer.cmp(0, 4, "\x89PNG")) {
            return false;
        }

        std::string first_chunk_type = buffer.read_string(12, 4);
        if (first_chunk_type == "IHDR") {
            info = ImageInfo(kFormatPng, "png", "png", "image/png");
            info.set_size(               //
                buffer.read_u32_be(16),  //
                buffer.read_u32_be(20)   //
            );
            return true;
        }
        else if (first_chunk_type == "CgBI") {
            if (buffer.size() >= 40 && buffer.read_string(28, 4) == "IHDR") {
                info = ImageInfo(kFormatPng, "png", "png", "image/png");
                info.set_size(               //
                    buffer.read_u32_be(32),  //
                    buffer.read_u32_be(36)   //
                );
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool try_psd(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 22) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 22);
        if (!buffer.cmp(0, 6, "8BPS\x00\x01")) {
            return false;
        }

        info = ImageInfo(kFormatPsd, "psd", "psd", "image/psd");
        info.set_size(               //
            buffer.read_u32_be(18),  //
            buffer.read_u32_be(14)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    inline bool try_qoi(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 12) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 12);
        if (!buffer.cmp(0, 4, "qoif")) {
            return false;
        }

        info = ImageInfo(kFormatQoi, "qoi", "qoi", "image/qoi");
        info.set_size(              //
            buffer.read_u32_be(4),  //
            buffer.read_u32_be(8)   //
        );
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://www.fileformat.info/format/tiff/corion.htm
    inline bool try_tiff(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 8) {
            return false;
        }
        auto buffer = ri.read_buffer(0, 8);
        if (!buffer.cmp_any_of(0, 2, { "\x49\x49", "\x4D\x4D" })) {
            return false;
        }
        bool swap_endian = buffer[0] == 0x4D;

        auto tiff_version = buffer.read_int<uint16_t>(2, swap_endian);
        if (tiff_version == 0x2A) {
            auto offset = buffer.read_int<uint32_t>(4, swap_endian);
            if (uint64_t(length) < uint64_t(offset) + 2) {
                return false;
            }

            buffer = ri.read_buffer(offset, 2);

            auto num_entry = buffer.read_int<uint16_t>(0, swap_endian);
            offset += 2;

            int64_t width = -1;
            int64_t height = -1;
            for (uint16_t i = 0; i < num_entry && (width == -1 || height == -1); ++i, offset += 12) {
                if (uint64_t(length) < uint64_t(offset) + 12) {
                    return false;
                }
                buffer = ri.read_buffer(offset, 12);

                auto tag = buffer.read_int<uint16_t>(0, swap_endian);
                auto type = buffer.read_int<uint16_t>(2, swap_endian);

                if (tag == 256) {  // Found ImageWidth entry
                    if (type == 3) {
                        width = buffer.read_int<uint16_t>(8, swap_endian);
                    }
                    else if (type == 4) {
                        width = buffer.read_int<uint32_t>(8, swap_endian);
                    }
                }
                else if (tag == 257) {  // Found ImageHeight entry
                    if (type == 3) {
                        height = buffer.read_int<uint16_t>(8, swap_endian);
                    }
                    else if (type == 4) {
                        height = buffer.read_int<uint32_t>(8, swap_endian);
                    }
                }
            }

            bool ok = width != -1 && height != -1;
            if (ok) {
                info = ImageInfo(kFormatTiff, "tiff", "tiff", "image/tiff");
                info.set_size(width, height);
            }
            return ok;
        }
        else if (tiff_version == 0x2B) {
            if (length < 16) {
                return false;
            }
            auto byte_size = buffer.read_int<uint16_t>(4, swap_endian);
            auto zero = buffer.read_int<uint16_t>(6, swap_endian);
            if (byte_size != 8 || zero != 0) {
                return false;
            }
            buffer = ri.read_buffer(8, 8);
            auto offset = buffer.read_int<uint64_t>(0, swap_endian);
            if (uint64_t(length) < offset + 8 || offset > std::numeric_limits<off_t>::max() - 8) {
                return false;
            }
            buffer = ri.read_buffer((off_t)offset, 8);
            auto num_entry = buffer.read_int<uint64_t>(0, swap_endian);
            offset += 8;

            int64_t width = -1;
            int64_t height = -1;
            for (uint64_t i = 0; i < num_entry && (width == -1 || height == -1); ++i, offset += 20) {
                if (uint64_t(length) < offset + 20 || offset > std::numeric_limits<off_t>::max() - 20) {
                    return false;
                }
                buffer = ri.read_buffer((off_t)offset, 20);

                auto tag = buffer.read_int<uint16_t>(0, swap_endian);
                auto type = buffer.read_int<uint16_t>(2, swap_endian);

                if (tag == 256) {  // Found ImageWidth entry
                    if (type == 3) {
                        width = buffer.read_int<uint16_t>(12, swap_endian);
                    }
                    else if (type == 4) {
                        width = buffer.read_int<uint32_t>(12, swap_endian);
                    }
                    else if (type == 16) {
                        auto w = buffer.read_int<uint64_t>(12, swap_endian);
                        if (w > std::numeric_limits<int64_t>::max()) {
                            // TODO: Size > INT64_MAX is not supported
                            return false;
                        }
                        width = (int64_t)w;
                    }
                }
                else if (tag == 257) {  // Found ImageHeight entry
                    if (type == 3) {
                        height = buffer.read_int<uint16_t>(12, swap_endian);
                    }
                    else if (type == 4) {
                        height = buffer.read_int<uint32_t>(12, swap_endian);
                    }
                    else if (type == 16) {
                        auto h = buffer.read_int<uint64_t>(12, swap_endian);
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
                info.set_size(width, height);
            }
            return ok;
        }
        else {
            return false;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // https://developers.google.com/speed/webp/docs/riff_container
    inline bool try_webp(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 16) {
            return false;
        }
        auto buffer = ri.read_buffer(0, std::min<size_t>(length, 30));
        if (!buffer.cmp(0, 4, "RIFF") || !buffer.cmp(8, 4, "WEBP")) {
            return false;
        }

        std::string type = buffer.read_string(12, 4);
        if (type == "VP8 " && buffer.size() >= 30) {
            info = ImageInfo(kFormatWebp, "webp", "webp", "image/webp");
            info.set_size(                        //
                buffer.read_u16_le(26) & 0x3FFF,  //
                buffer.read_u16_le(28) & 0x3FFF   //
            );
            return true;
        }
        else if (type == "VP8L" && buffer.size() >= 25) {
            uint32_t n = buffer.read_u32_le(21);
            info = ImageInfo(kFormatWebp, "webp", "webp", "image/webp");
            info.set_size(                //
                (n & 0x3FFF) + 1,         //
                ((n >> 14) & 0x3FFF) + 1  //
            );
            return true;
        }
        else if (type == "VP8X" && buffer.size() >= 30) {
            uint8_t extended_header = buffer.read_u8(20);
            bool valid_start = (extended_header & 0xc0) == 0;
            bool valid_end = (extended_header & 0x01) == 0;
            if (valid_start && valid_end) {
                info = ImageInfo(kFormatWebp, "webp", "webp", "image/webp");
                info.set_size(                                        //
                    (buffer.read_u32_le(24) & 0x00FFFFFF) + 1,        //
                    ((buffer.read_u32_le(26) & 0xFFFFFF00) >> 8) + 1  //
                );
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // TODO Not rigorous enough, keep it as last detector
    // https://www.fileformat.info/format/tga/corion.htm
    inline bool try_tga(ReadInterface& ri, size_t length, ImageInfo& info) {
        if (length < 18) {
            return false;
        }

        auto buffer = ri.read_buffer((off_t)(length - 18), 18);

        if (buffer.cmp(0, 18, "TRUEVISION-XFILE.\x00")) {
            if (length < 18 + 16) {
                return false;
            }
            buffer = ri.read_buffer(0, 18);
            info = ImageInfo(kFormatTga, "tga", "tga", "image/tga");
            info.set_size(               //
                buffer.read_u16_le(12),  //
                buffer.read_u16_le(14)   //
            );
            return true;
        }

        buffer = ri.read_buffer(0, 18);

        uint8_t id_len = buffer.read_u8(0);
        if (length < (size_t)id_len + 18) {
            return false;
        }

        uint8_t color_map_type = buffer.read_u8(1);
        uint8_t image_type = buffer.read_u8(2);
        uint16_t first_color_map_entry_index = buffer.read_u16_le(3);
        uint16_t color_map_length = buffer.read_u16_le(5);
        uint8_t color_map_entry_size = buffer.read_u8(7);
        // uint16_t x_origin = buffer.read_u16_le(8);
        // uint16_t y_origin = buffer.read_u16_le(10);
        uint16_t w = buffer.read_u16_le(12);
        uint16_t h = buffer.read_u16_le(14);
        // uint8_t pixel_depth = buffer.read_u8(16);
        // uint8_t flags = buffer.read_u8(17);

        if (color_map_type == 0) {  // no color map
            if (image_type == 0 || image_type == 2 || image_type == 3 || image_type == 10 || image_type == 11 ||
                image_type == 32 || image_type == 33) {
                if (first_color_map_entry_index == 0 && color_map_length == 0 && color_map_entry_size == 0) {
                    info = ImageInfo(kFormatTga, "tga", "tga", "image/tga");
                    info.set_size(w, h);
                    return true;
                }
            }
        }
        else if (color_map_type == 1) {  // 256 entry palette
            if (image_type == 1 || image_type == 9) {
                info = ImageInfo(kFormatTga, "tga", "tga", "image/tga");
                info.set_size(w, h);
                return true;
            }
        }

        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    inline bool try_pxm(ReadInterface& ri, size_t length, ImageInfo& info) {
        int index = 0;
        const unsigned int default_length = 256;
        // Clamp the header read to the actual file length: files smaller
        // than the default 256-byte header would trip read_buffer's bounds
        // assert (and read out of bounds in release builds).
        size_t bufLen = (std::min)((size_t)default_length, length);
        if (bufLen < 11) return false;      // too small to hold "Px\nw h\n"
        Buffer buf = ri.read_buffer((off_t)0, bufLen);
        unsigned char ch;
        while (index < static_cast<int>(buf.size()) && (ch = buf.read_u8((off_t)index))) {
            if (ch == '#') {
                index++;
                // Discard the rest of the line
                while (index < static_cast<int>(buf.size()) &&
                       (ch = buf.read_u8((off_t)index)) && ch != '\n')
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
        if (index + 2 > static_cast<int>(buf.size())) {
            return false;
        }
        auto buffer = buf.read_string((off_t)index, 2);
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
        if (index + 8 > static_cast<int>(buf.size())) {
            return false;
        }
        std::string sizeStr = buf.read_string(index, 8);
        index += 8;
        sscanf(sizeStr.c_str(), "%d %d", &width, &height);
        if (!buffer.compare(0, 2, "P1") || !buffer.compare(0, 2, "P4"))
        {

            if (width <= 0 || height <= 0) {
                return false;
            }
            info = ImageInfo(kFormatPbm, "pbm", "pbm", "image/pbm");
            info.set_size(width, height, 1);
        }
        else if (!buffer.compare(0, 2, "P2") || !buffer.compare(0, 2, "P5"))
        {

            if (width <= 0 || height <= 0) {
                return false;
            }
            info = ImageInfo(kFormatPgm, "pgm", "pgm", "image/pgm");
            info.set_size(width, height, 1);
        }
        else if (!buffer.compare(0, 2, "P3") || !buffer.compare(0, 2, "P6"))
        {

            if (width <= 0 || height <= 0) {
                return false;
            }
            info = ImageInfo(kFormatPpm, "ppm", "ppm", "image/ppm");
            info.set_size(width, height, 3);
        }
        else
        {
            return false;
        }
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    inline bool try_xxm(ReadInterface& ri, size_t length, ImageInfo& info) {
        // Scan a generous header window: XBM files may carry long comment
        // banners before the #define lines.  Still clamped to the file
        // length (see try_pxm) so small files never read out of bounds.
        const unsigned int default_length = 4096;
        size_t bufLen = (std::min)((size_t)default_length, length);
        auto buffer = ri.read_buffer((off_t)0, bufLen);
        // Use buffer as string, length is the size (maybe buffer.size() is enough)
        // We'll work with buffer.c_str() up to length.
        // First check XBM
        std::string bytes_string = buffer.read_string(0, bufLen);
        std::istringstream iss(bytes_string);
        std::string line;
        int found_w = -1, found_h = -1;
        while (std::getline(iss, line)) {
            // skip leading whitespace
            size_t pos = line.find_first_not_of(" \t");
            if (pos == std::string::npos) continue;
            if (line[pos] != '#') continue;
            // check for #define
            if (line.substr(pos, 7) != "#define") continue;
            // parse macro name and value
            size_t name_start = pos + 7;
            name_start = line.find_first_not_of(" \t", name_start);
            if (name_start == std::string::npos) continue;
            size_t name_end = line.find_first_of(" \t", name_start);
            if (name_end == std::string::npos) continue;
            std::string macro = line.substr(name_start, name_end - name_start);
            // value starts after whitespace
            size_t val_start = line.find_first_not_of(" \t", name_end);
            if (val_start == std::string::npos) continue;
            std::string val_str = line.substr(val_start);
            // remove trailing comments? simple: stop at first space or comment
            // but we can just parse integer
            int val = 0;
            try {
                // base 0: accept decimal as well as 0x-prefixed hex values
                // (machine-generated XBM occasionally emits hex dims).
                val = std::stoi(val_str, nullptr, 0);
            }
            catch (...) { continue; }
            // check macro name ending with "width" or "height"
            if (macro.size() >= 5 && macro.substr(macro.size() - 5) == "width") {
                found_w = val;
            }
            else if (macro.size() >= 6 && macro.substr(macro.size() - 6) == "height") {
                found_h = val;
            }
        }
        if (found_w > 0 && found_h > 0) {
            info = ImageInfo(kFormatXbm, "xbm", "xbm", "image/xbm");
            info.set_size(found_w, found_h, 1);
            return true;
        }
        // Check XPM
        // Look for first string literal
        const char* ptr = bytes_string.c_str();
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
        std::string first_line(ptr + start, i - start);
        // Now parse four integers: width, height, num_colors, chars_per_pixel
        std::istringstream iss2(first_line);
        int nc, cpp; // chars per pixel
        if (iss2 >> w >> h >> nc >> cpp) {
            // cpp is usually 1, but we ignore it
            // Need also check that the file contains array of strings? Not necessary.
            info = ImageInfo(kFormatXpm, "xpm", "xpm", "image/xpm");
            info.set_size(w, h, cpp);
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
    inline bool try_svg(ReadInterface& ri, size_t length, ImageInfo& info) {
        const unsigned int default_length = 4096;
        size_t bufLen = (std::min)((size_t)default_length, length);
        if (bufLen < 4) return false;
        Buffer buf = ri.read_buffer((off_t)0, bufLen);
        std::string head = buf.read_string(0, bufLen);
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
        info.set_size(width, height, 4);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // -----------------------------------------------------------------------------
    // Main heuristic guessing function.
    // Tries common formats and checks if the data size matches a known resolution.
    // -----------------------------------------------------------------------------
    inline bool try_raw(ReadInterface& ri, size_t length, ImageInfo& info) {
    if (length < 8) return false;
    auto buffer = ri.read_buffer(0, 8);

    // TIFF-based RAW (CR2, NEF, DNG, ARW, ORF, etc.) — same header as TIFF.
    // Distinguish from plain TIFF by checking IFD0 for camera-specific tags:
    // Make (271), Model (272), or MakerNote (0x927C).
    if (buffer.cmp(0, 4, "II\x1a\x00") || buffer.cmp(0, 4, "MM\x00\x2a")) {
        bool swap_endian = (buffer[0] == 0x4D);
        auto offset = buffer.read_int<uint32_t>(4, swap_endian);
        if (uint64_t(length) >= uint64_t(offset) + 2) {
            buffer = ri.read_buffer(offset, 2);
            auto num_entry = buffer.read_int<uint16_t>(0, swap_endian);
            offset += 2;
            for (uint16_t i = 0; i < num_entry; ++i, offset += 12) {
                if (uint64_t(length) < uint64_t(offset) + 12) break;
                buffer = ri.read_buffer(offset, 12);
                auto tag = buffer.read_int<uint16_t>(0, swap_endian);
                // Make (271), Model (272), MakerNote (37500)
                if (tag == 271 || tag == 272 || tag == 0x927C) {
                    info = ImageInfo(kFormatRaw, "raw", "raw", "image/x-raw");
                    info.set_size(-1, -1);
                    return true;
                }
            }
        }
        // TIFF header matched but no camera tags — not a RAW file
        return false;
    }

    // MRW (Minolta raw)
    if (buffer.cmp(0, 4, "\x00MRM")) {
        info = ImageInfo(kFormatRaw, "raw", "raw", "image/x-raw");
        info.set_size(-1, -1);
        return true;
    }

    // RAF (Fujifilm raw)
    if (buffer.cmp(0, 8, "FUJIFILM")) {
        info = ImageInfo(kFormatRaw, "raw", "raw", "image/x-raw");
        info.set_size(-1, -1);
        return true;
    }

    return false;
}

inline bool try_img(ReadInterface& ri, size_t length, ImageInfo& info) {
    // Format specification: name, required alignment, and function to compute
    // expected data size from width and height.
    struct FormatSpec {
        const char* name;
        Format format;
        double factor;
        int align;          // width and height must be multiples of this
        size_t(*calc_size)(int w, int h);
    };

    // -------------------------------------------------------------------------
    // Size calculators for different formats (bytes per frame)
    // -------------------------------------------------------------------------
    // RGBA: 4 bytes per pixel
    auto rgba_size = [](int w, int h) -> size_t { return w * h * 4; };
    // RGB24: 3 bytes per pixel
    auto rgb24_size = [](int w, int h) -> size_t { return w * h * 3; };
    // NV12: Y plane (w*h) + interleaved UV plane (w*h/2) -> total 1.5 * w*h
    auto nv12_size = [](int w, int h) -> size_t { return w * h * 3 / 2; };
    // P010: 10‑bit YUV 4:2:0 stored in 16‑bit words (little endian).
    // Y plane: w*h*2, UV plane: (w/2)*(h/2)*2*2 = w*h/2*2 = w*h? Wait: recalc properly.
    //   For P010 each sample is 2 bytes. Y plane => w * h * 2.
    //   UV plane: (w/2)*(h/2) samples each of U and V, each sample 2 bytes => (w/2)*(h/2)*2*2 = w*h.
    //   Total = w*h*2 + w*h = 3 * w * h.
    auto p010_size = [](int w, int h) -> size_t { return w * h * 3; };
    // I420: planar YUV 4:2:0, Y = w*h, U = w/2*h/2, V = w/2*h/2 => total 1.5*w*h
    auto i420_size = [](int w, int h) -> size_t { return w * h * 3 / 2; };
    // YUYV / YUY2: 2 bytes per pixel (packed YUYV)
    auto yuyv_size = [](int w, int h) -> size_t { return w * h * 2; };

    // List of supported formats
    const std::vector<FormatSpec> formats = {
        {"nv12",kFormatNv12,1.5, 2, nv12_size},   // width and height must be even
        {"p010",kFormatP010,3.0, 2, p010_size},   // 10‑bit, requires even dimensions
        {"yuy2",kFormatYuy2,2.0, 2, yuyv_size},
        {"yuyv",kFormatYuyv,2.0, 2, yuyv_size},     // often requires even width
        {"rgba",kFormatRgba,4.0, 1, rgba_size},
        {"rgb24",kFormatRgb24,3.0, 1, rgb24_size},
        {"i420",kFormatI420,1.5, 2, i420_size}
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
                if (fmt.calc_size(w, h) == length) {
                    info = ImageInfo(fmt.format, (const char*)fmt.name, (const char*)fmt.name, (const char*)fmt.name);
                    info.set_size(w, h);
                    return true;
                }
            }
        }

        // If common resolutions fail, try a more general heuristic:
        // compute total pixels = length / avg_bytes_per_pixel.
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
                if (fmt.calc_size(w, h) == length) {
                    info = ImageInfo(fmt.format, (const char*)fmt.name,
                        (const char*)fmt.name, (const char*)fmt.name);
                    info.set_size(w, h);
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
    constexpr bool check_format_order(const DetectorInfo(&dl)[N]) {
        return check_format_order_<N>::check(dl);
    }

    inline ImageInfo parse(ReadInterface& ri,                               //
        Format most_likely_format,                       //
        const std::vector<Format>& likely_formats = {},  //
        bool must_be_one_of_likely_formats = false) {    //
        size_t length = ri.length();

        constexpr DetectorInfo dl[] = {
            {kFormatAvif,           kDetectorIndexAvifHeic,            try_avif_heic},
            { kFormatBmp,                kDetectorIndexBmp,                  try_bmp},
            { kFormatCur,             kDetectorIndexCurIco,              try_cur_ico},
            { kFormatDds,                kDetectorIndexDds,                  try_dds},
            { kFormatGif,                kDetectorIndexGif,                  try_gif},
            { kFormatHdr,                kDetectorIndexHdr,                  try_hdr},
            {kFormatHeic,           kDetectorIndexAvifHeic,            try_avif_heic},
            {kFormatIcns,               kDetectorIndexIcns,                 try_icns},
            { kFormatIco,             kDetectorIndexCurIco,              try_cur_ico},
            { kFormatJ2k, kDetectorIndexJpeg2000CodeStream, try_jpeg2000_code_stream},
            { kFormatJp2,           kDetectorIndexJpeg2000,             try_jpeg2000},
            { kFormatJph,           kDetectorIndexJpeg2000,             try_jpeg2000},
            { kFormatJpx,           kDetectorIndexJpeg2000,             try_jpeg2000},
            {kFormatJpeg,                kDetectorIndexJpg,                  try_jpg},
            { kFormatKtx,                kDetectorIndexKtx,                  try_ktx},
            { kFormatPng,                kDetectorIndexPng,                  try_png},
            { kFormatPsd,                kDetectorIndexPsd,                  try_psd},
            { kFormatQoi,                kDetectorIndexQoi,                  try_qoi},
            { kFormatRaw,              kDetectorIndexRaw,                 try_raw},
            {kFormatTiff,               kDetectorIndexTiff,                 try_tiff},
            {kFormatWebp,               kDetectorIndexWebp,                 try_webp},
            { kFormatTga,                kDetectorIndexTga,                  try_tga},
            { kFormatPpm,                kDetectorIndexPpm,                  try_pxm},
            { kFormatPgm,                kDetectorIndexPgm,                  try_pxm},
            { kFormatPbm,                kDetectorIndexPbm,                  try_pxm},
            { kFormatXpm,                kDetectorIndexXpm,                  try_xxm},
            { kFormatXbm,                kDetectorIndexXbm,                  try_xxm},
            { kFormatRgba,                kDetectorIndexRgba,                  try_img},
            { kFormatRgb24,                kDetectorIndexRgb24,                  try_img},
            { kFormatNv12,                kDetectorIndexNv12,                  try_img},
            { kFormatP010,                kDetectorIndexP010,                  try_img},
            { kFormatI420,                kDetectorIndexI420,                  try_img},
            { kFormatYuy2,                kDetectorIndexYuy2,                  try_img},
            { kFormatYuyv,                kDetectorIndexYuyv,                  try_img},
            { kFormatSvg,                kDetectorIndexSvg,                  try_svg}
        };
        static_assert(FORMAT_COUNT == countof(dl), "FORMAT_COUNT != countof(dl)");
        static_assert(check_format_order(dl), "Format order is incorrect");

        bool tried[DETECTOR_COUNT] = { false };

        ImageInfo info;

        if (most_likely_format != Format::kFormatUnknown) {
            auto detector = dl[most_likely_format - 1];
            if (detector.detect(ri, length, info)  //
                && (!must_be_one_of_likely_formats || info.format() == most_likely_format)) {
                return info;
            }
            tried[detector.index] = true;
        }

        for (auto format : likely_formats) {
            if (format == Format::kFormatUnknown) {
                continue;
            }
            auto detector = dl[format - 1];
            if (tried[detector.index]) {
                continue;
            }
            if (detector.detect(ri, length, info)  //
                && (!must_be_one_of_likely_formats || info.format() == format)) {
                return info;
            }
            tried[detector.index] = true;
        }

        if (must_be_one_of_likely_formats) {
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

    inline ImageInfo parse(ReadInterface& ri,                               //
        const std::vector<Format>& likely_formats = {},  //
        bool must_be_one_of_likely_formats = false) {    //
        return parse(ri, Format::kFormatUnknown, likely_formats, must_be_one_of_likely_formats);
    }

    template <typename ReaderType, typename InputType>
    inline ImageInfo parse(const InputType& input,                          //
        Format most_likely_format,                       //
        const std::vector<Format>& likely_formats = {},  //
        bool must_be_one_of_likely_formats = false) {    //
        ReaderType reader(input);
        size_t length = reader.size();
        ReadFunc read_func = [&reader](void* buf, off_t offset, size_t size) { reader.read(buf, offset, size); };
        ReadInterface ri(read_func, length);
        return parse(ri, most_likely_format, likely_formats, must_be_one_of_likely_formats);
    }

    template <typename ReaderType, typename InputType>
    inline ImageInfo parse(const InputType& input,                          //
        const std::vector<Format>& likely_formats = {},  //
        bool must_be_one_of_likely_formats = false) {    //
        return parse<ReaderType>(input, Format::kFormatUnknown, likely_formats, must_be_one_of_likely_formats);
    }

}  // namespace imageinfo

#ifdef __clang__
#pragma clang diagnostic pop
#endif

#endif  // IMAGEINFO_IMAGEINFO_H
