// Keeps saved settings in flash. Two sectors near the end of flash take turns,
// so the previous copy survives if power is lost while writing.
//
// Writing and erasing stop both cores from running out of flash for tens of
// milliseconds. The other core must have called flash_safe_execute_core_init.

#pragma once

#include <cstddef>
#include <cstdint>

// The newest saved data, or nullptr if there is none. Gives its size.
const uint8_t* storage_read(std::size_t* size);

// Saves data, unless it matches what is already saved. Returns false if it could
// not be written.
bool storage_write(const uint8_t* data, std::size_t size);

// Removes everything saved. Returns false if it could not be erased.
bool storage_erase();
