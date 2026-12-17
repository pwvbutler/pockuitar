#include "hw/storage.h"

#include <cstring>

#include "hardware/flash.h"
#include "pico/flash.h"

#include "core/record.h"

namespace {

constexpr int NUM_COPIES = 2;
// The last sector is left free, since copying a program onto the board's USB
// drive can erase it.
constexpr uint32_t FIRST_OFFSET = PICO_FLASH_SIZE_BYTES - (NUM_COPIES + 1) * FLASH_SECTOR_SIZE;
constexpr uint32_t LOCKOUT_TIMEOUT_MS = 100;

// A record being built, in RAM since flash cannot be read while it is written.
uint8_t record[FLASH_SECTOR_SIZE];

uint32_t offset_of(int copy) {
    return FIRST_OFFSET + copy * FLASH_SECTOR_SIZE;
}

const uint8_t* contents(int copy) {
    return reinterpret_cast<const uint8_t*>(XIP_BASE + offset_of(copy));
}

// The copy holding the newest complete record, or -1 if neither holds one.
int newest(std::size_t* size, uint32_t* sequence) {
    int found = -1;
    for (int copy = 0; copy < NUM_COPIES; ++copy) {
        std::size_t copy_size;
        uint32_t number;
        if (check_record(contents(copy), FLASH_SECTOR_SIZE, &copy_size, &number) &&
            (found < 0 || number > *sequence)) {
            found = copy;
            *size = copy_size;
            *sequence = number;
        }
    }
    return found;
}

struct Write {
    uint32_t offset;
    std::size_t length;
};

void write_sector(void* param) {
    const Write& write = *static_cast<const Write*>(param);
    flash_range_erase(write.offset, FLASH_SECTOR_SIZE);
    flash_range_program(write.offset, record, write.length);
}

void erase_sectors(void*) {
    flash_range_erase(FIRST_OFFSET, NUM_COPIES * FLASH_SECTOR_SIZE);
}

}  // namespace

const uint8_t* storage_read(std::size_t* size) {
    uint32_t sequence = 0;
    const int copy = newest(size, &sequence);
    return copy < 0 ? nullptr : contents(copy) + RECORD_HEADER_SIZE;
}

bool storage_write(const uint8_t* data, std::size_t size) {
    if (size > FLASH_SECTOR_SIZE - RECORD_HEADER_SIZE) {
        return false;
    }
    std::size_t old_size = 0;
    uint32_t sequence = 0;
    const int old = newest(&old_size, &sequence);
    if (old >= 0 && old_size == size && std::memcmp(contents(old) + RECORD_HEADER_SIZE, data, size) == 0) {
        return true;
    }

    // Flash is programmed in whole pages.
    const std::size_t length = (RECORD_HEADER_SIZE + size + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE;
    std::memset(record, 0xFF, length);
    std::memcpy(record + RECORD_HEADER_SIZE, data, size);
    seal_record(record, size, sequence + 1);

    const int copy = old == 0 ? 1 : 0;
    Write write = {offset_of(copy), length};
    return flash_safe_execute(write_sector, &write, LOCKOUT_TIMEOUT_MS) == PICO_OK &&
           std::memcmp(contents(copy), record, length) == 0;
}

bool storage_erase() {
    return flash_safe_execute(erase_sectors, nullptr, LOCKOUT_TIMEOUT_MS) == PICO_OK;
}
