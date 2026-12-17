// Plays 16 bit stereo audio through an I2S DAC such as the PCM5102A, using one
// PIO state machine and two DMA channels.
//
// The channels take turns, each playing one of two buffers and then starting the
// other, so sound carries on while the next block is filled. Call wait for the
// buffer to fill, and fill it before the other one finishes playing. If neither
// is filled for a while, the two buffers repeat.

#pragma once

#include <cstdint>

#include "hardware/pio.h"

// Frames in each buffer.
constexpr int I2S_BLOCK = 256;
// The size of a buffer in bytes, as a power of two. Each channel's read address
// wraps at this size, so it needs no attention between buffers.
constexpr int I2S_BUFFER_BITS = 10;
static_assert((1 << I2S_BUFFER_BITS) == I2S_BLOCK * sizeof(uint32_t), "a buffer is a power of two in size");

// One frame, with the same sample on both channels.
constexpr uint32_t i2s_frame(int16_t sample) {
    const uint32_t half = static_cast<uint16_t>(sample);
    return (half << 16) | half;
}

class I2sOut {
public:
    // Claims a state machine and two DMA channels. The word clock is the pin
    // after the bit clock. The sample rate is exact when the system clock is a
    // multiple of 64 times it.
    void init(uint data_pin, uint bit_clock_pin, int sample_rate);

    // Starts playing, beginning with both buffers silent.
    void start();

    // Waits for a buffer to finish playing and returns it to be filled with
    // I2S_BLOCK frames.
    uint32_t* wait();

    // True if the buffer now playing finished before the last one from wait was
    // filled, so old sound was repeated.
    bool late() const;

private:
    PIO pio_ = pio0;
    uint sm_ = 0;
    int channels_[2] = {};
    int next_ = 0;
    // Each buffer must start on a multiple of its size for the wrap to work.
    alignas(I2S_BLOCK * sizeof(uint32_t)) uint32_t buffers_[2][I2S_BLOCK] = {};
};
