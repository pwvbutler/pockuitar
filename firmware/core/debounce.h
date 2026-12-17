// Removes switch bounce from sampled keys. A key changes state after it has read
// the same new way for several samples in a row. This file has no hardware
// dependencies.

#pragma once

#include <cstdint>

#include "core/keys.h"

// Samples in a row that must agree before a key changes state.
constexpr int DEBOUNCE_SAMPLES = 5;

// Keys that changed state, with one bit per key.
struct KeyChanges {
    uint32_t pressed = 0;
    uint32_t released = 0;
};

class Debouncer {
public:
    // Takes a sample with a bit set for each key that reads as down. All keys
    // start up.
    KeyChanges update(uint32_t sample);

private:
    uint32_t down_ = 0;
    // Samples in a row in which each key has differed from its state.
    uint8_t count_[NUM_KEYS] = {};
};
