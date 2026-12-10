#pragma once

// The byte plumbing every save codec shares -- PHASE 14.
//
// Little-endian by hand, the house style social.cpp / items.cpp /
// journal_index.cpp already write, so a save is byte-identical across both
// toolchains and nobody's struct layout ever reaches a file. Integers only:
// there is no put for a float and there never will be.
//
// The reader is STICKY: the first read past the end (or a string longer than
// what is left) flips ok() to false and every read after it answers zero.
// A codec reads everything, checks ok() and done() once at the end, validates
// what it read, and only THEN commits -- that is what makes every decodeSave
// atomic. A count is read through count(), which refuses a number of rows the
// remaining bytes could not possibly hold, so a corrupt count cannot spin a
// loop four billion times before failing.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::sim::savebytes {

inline void putU8(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

inline void putBool(std::vector<std::uint8_t>& out, bool v) {
    out.push_back(v ? std::uint8_t{1} : std::uint8_t{0});
}

inline void putU16(std::vector<std::uint8_t>& out, std::uint32_t v) {
    putU8(out, v);
    putU8(out, v >> 8U);
}

inline void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    putU8(out, v);
    putU8(out, v >> 8U);
    putU8(out, v >> 16U);
    putU8(out, v >> 24U);
}

inline void putI32(std::vector<std::uint8_t>& out, std::int32_t v) {
    putU32(out, static_cast<std::uint32_t>(v));
}

inline void putU64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    putU32(out, static_cast<std::uint32_t>(v & 0xFFFFFFFFULL));
    putU32(out, static_cast<std::uint32_t>(v >> 32U));
}

inline void putI64(std::vector<std::uint8_t>& out, std::int64_t v) {
    putU64(out, static_cast<std::uint64_t>(v));
}

/// u32 length, then the bytes.
inline void putStr(std::vector<std::uint8_t>& out, std::string_view s) {
    putU32(out, static_cast<std::uint32_t>(s.size()));
    for (const char c : s) {
        out.push_back(static_cast<std::uint8_t>(static_cast<unsigned char>(c)));
    }
}

/// u32 length, then the bytes. How a sub-codec's whole image nests inside
/// another one.
inline void putBlob(std::vector<std::uint8_t>& out, std::span<const std::uint8_t> bytes) {
    putU32(out, static_cast<std::uint32_t>(bytes.size()));
    out.insert(out.end(), bytes.begin(), bytes.end());
}

/// Two-char magic and a version byte, the head every codec here opens with.
inline void putHead(std::vector<std::uint8_t>& out, char m0, char m1, std::uint8_t version) {
    putU8(out, static_cast<std::uint32_t>(static_cast<unsigned char>(m0)));
    putU8(out, static_cast<std::uint32_t>(static_cast<unsigned char>(m1)));
    putU8(out, version);
}

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) noexcept : data_(data) {}

    [[nodiscard]] bool ok() const noexcept { return ok_; }
    /// Everything read, nothing left over, nothing ran short.
    [[nodiscard]] bool done() const noexcept { return ok_ && pos_ == data_.size(); }
    [[nodiscard]] std::size_t remaining() const noexcept {
        return ok_ ? data_.size() - pos_ : 0;
    }
    /// Bytes consumed so far.
    [[nodiscard]] std::size_t position() const noexcept { return pos_; }

    /// True when the next three bytes are exactly this head. Consumes them
    /// either way; a wrong head is a failed read.
    bool head(char m0, char m1, std::uint8_t version) noexcept {
        const std::uint8_t a = u8();
        const std::uint8_t b = u8();
        const std::uint8_t v = u8();
        if (!ok_ || a != static_cast<std::uint8_t>(m0) || b != static_cast<std::uint8_t>(m1) ||
            v != version) {
            ok_ = false;
        }
        return ok_;
    }

    std::uint8_t u8() noexcept {
        if (!ok_ || pos_ + 1U > data_.size()) {
            ok_ = false;
            return 0;
        }
        return data_[pos_++];
    }

    /// A byte that must be 0 or 1. Anything else is a malformed image.
    bool boolean() noexcept {
        const std::uint8_t v = u8();
        if (v > 1U) {
            ok_ = false;
        }
        return v == 1U;
    }

    std::uint16_t u16() noexcept {
        const std::uint32_t lo = u8();
        const std::uint32_t hi = u8();
        return static_cast<std::uint16_t>(lo | (hi << 8U));
    }

    std::uint32_t u32() noexcept {
        if (!ok_ || pos_ + 4U > data_.size()) {
            ok_ = false;
            return 0;
        }
        const std::uint32_t v = static_cast<std::uint32_t>(data_[pos_]) |
                                (static_cast<std::uint32_t>(data_[pos_ + 1U]) << 8U) |
                                (static_cast<std::uint32_t>(data_[pos_ + 2U]) << 16U) |
                                (static_cast<std::uint32_t>(data_[pos_ + 3U]) << 24U);
        pos_ += 4U;
        return v;
    }

    std::int32_t i32() noexcept { return static_cast<std::int32_t>(u32()); }

    std::uint64_t u64() noexcept {
        const std::uint64_t lo = u32();
        const std::uint64_t hi = u32();
        return lo | (hi << 32U);
    }

    std::int64_t i64() noexcept { return static_cast<std::int64_t>(u64()); }

    std::string str() {
        const std::uint32_t len = u32();
        if (!ok_ || len > data_.size() - pos_) {
            ok_ = false;
            return {};
        }
        std::string s(reinterpret_cast<const char*>(data_.data() + pos_), len);
        pos_ += len;
        return s;
    }

    /// A nested image. A view into the reader's own buffer -- copy it out if
    /// it has to outlive that buffer.
    std::span<const std::uint8_t> blob() noexcept {
        const std::uint32_t len = u32();
        if (!ok_ || len > data_.size() - pos_) {
            ok_ = false;
            return {};
        }
        const std::span<const std::uint8_t> out = data_.subspan(pos_, len);
        pos_ += len;
        return out;
    }

    /// A row count, refused when `minRowBytes` bytes a row would not fit in
    /// what is left -- the guard that stops a corrupt count before the loop.
    std::uint32_t count(std::size_t minRowBytes) noexcept {
        const std::uint32_t n = u32();
        if (!ok_) {
            return 0;
        }
        if (minRowBytes > 0 && static_cast<std::size_t>(n) > (data_.size() - pos_) / minRowBytes) {
            ok_ = false;
            return 0;
        }
        return n;
    }

    /// Marks the image malformed: a value read fine but means nothing.
    void fail() noexcept { ok_ = false; }

private:
    std::span<const std::uint8_t> data_;
    std::size_t pos_ = 0;
    bool ok_ = true;
};

/// A copy of a span, for the codecs that still take a vector.
[[nodiscard]] inline std::vector<std::uint8_t> toVector(std::span<const std::uint8_t> bytes) {
    return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
}

}  // namespace granadad::sim::savebytes
