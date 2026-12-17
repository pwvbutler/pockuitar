#include "core/record.h"

#include "core/bytes.h"

namespace {

constexpr uint32_t MAGIC = 0x53595347;
// The checksum covers everything in the record after its own place.
constexpr std::size_t CHECKED_FROM = 8;

// The CRC 32 used by zip files.
uint32_t crc32(const uint8_t* data, std::size_t size) {
    uint32_t crc = 0xFFFFFFFF;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (0xEDB88320 & (0u - (crc & 1)));
        }
    }
    return ~crc;
}

}  // namespace

void seal_record(uint8_t* record, std::size_t data_size, uint32_t sequence) {
    ByteWriter rest(record + CHECKED_FROM);
    rest.u32(sequence);
    rest.u32(RECORD_VERSION | static_cast<uint32_t>(data_size) << 16);
    ByteWriter start(record);
    start.u32(MAGIC);
    start.u32(crc32(record + CHECKED_FROM, RECORD_HEADER_SIZE - CHECKED_FROM + data_size));
}

bool check_record(const uint8_t* record, std::size_t capacity, std::size_t* data_size, uint32_t* sequence) {
    ByteReader header(record);
    if (header.u32() != MAGIC) {
        return false;
    }
    const uint32_t crc = header.u32();
    const uint32_t number = header.u32();
    const uint32_t version_and_size = header.u32();
    const std::size_t size = version_and_size >> 16;
    if ((version_and_size & 0xFFFF) != RECORD_VERSION || size > capacity - RECORD_HEADER_SIZE) {
        return false;
    }
    if (crc32(record + CHECKED_FROM, RECORD_HEADER_SIZE - CHECKED_FROM + size) != crc) {
        return false;
    }
    *data_size = size;
    *sequence = number;
    return true;
}
