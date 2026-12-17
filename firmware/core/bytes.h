// Writes values into a byte buffer and reads them back, little endian. The
// buffer must be large enough for everything written or read. This file has no
// hardware dependencies.

#pragma once

#include <cstddef>
#include <cstdint>

class ByteWriter {
public:
    explicit ByteWriter(uint8_t* out) : out_(out) {}

    void u8(uint8_t value) { out_[size_++] = value; }
    void u32(uint32_t value) {
        for (int i = 0; i < 4; ++i) {
            u8(static_cast<uint8_t>(value >> (8 * i)));
        }
    }
    // The number of bytes written.
    std::size_t size() const { return size_; }

private:
    uint8_t* out_;
    std::size_t size_ = 0;
};

class ByteReader {
public:
    explicit ByteReader(const uint8_t* in) : in_(in) {}

    uint8_t u8() { return in_[at_++]; }
    uint32_t u32() {
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            value |= static_cast<uint32_t>(u8()) << (8 * i);
        }
        return value;
    }

private:
    const uint8_t* in_;
    std::size_t at_ = 0;
};
