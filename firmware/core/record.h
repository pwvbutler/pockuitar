// Frames saved settings so that a damaged or partly written copy is not used.
// A record is a header followed by the data. The header holds a checksum and a
// sequence number that is higher in each newer record. This file has no
// hardware dependencies.

#pragma once

#include <cstddef>
#include <cstdint>

constexpr std::size_t RECORD_HEADER_SIZE = 16;

// Change this when the layout of the saved data changes, so that older records
// are ignored.
constexpr uint16_t RECORD_VERSION = 1;

// Writes the header of a record whose data is already in place after it.
void seal_record(uint8_t* record, std::size_t data_size, uint32_t sequence);

// True if the record, which has room for capacity bytes, is complete and has
// this version. Gives its data size and sequence number.
bool check_record(const uint8_t* record, std::size_t capacity, std::size_t* data_size, uint32_t* sequence);
