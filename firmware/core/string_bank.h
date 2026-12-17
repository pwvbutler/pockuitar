// Karplus-Strong plucked strings in fixed point, one voice per guitar string.
//
// Each voice is a circular delay line of 16 bit samples. A pluck fills one
// period of the line with noise, and every sample the oldest value is read
// back, lowpass filtered and written in again slightly quieter. The delay is
// read at a fractional position so any pitch can be tuned.
//
// There is no floating point in render, since the RP2040 has no FPU. Pluck and
// slide use some float to turn a note into a delay and a gain, once per call.
//
// Fractions such as the damping are Q15 numbers, where 32768 is 1.0. Delays
// are Q16 numbers of samples. This file has no hardware dependencies.
//
// A bank holds about 32 KB, so make it static or global. The Pico's default
// stack is far smaller.

#pragma once

#include <cstdint>

#include "core/guitar.h"

// A power of two, so positions wrap with a mask. At 48 kHz it holds notes down
// to about 24 Hz, around MIDI note 19. Lower notes are played at the lowest
// pitch the buffer allows.
constexpr int BUFFER_SIZE = 2048;

constexpr int32_t Q15_ONE = 32768;

// A pluck at velocity 1.0 peaks at a quarter of the 16 bit range, so lead notes
// can be plucked up to 4 times harder without overflowing the delay line.
constexpr int VELOCITY_HEADROOM_SHIFT = 2;
constexpr int32_t VELOCITY_MAX = Q15_ONE << VELOCITY_HEADROOM_SHIFT;

constexpr int32_t to_q15(float value) {
    return static_cast<int32_t>(value * Q15_ONE + 0.5f);
}

class StringBank {
public:
    // Sets the sample rate and silences every string. Settings keep their values.
    void init(int sample_rate);

    // Plucks a string at a MIDI note. Velocity is Q15, so 32768 is 1.0, and is
    // kept between 0 and VELOCITY_MAX.
    void pluck(int string, int midi, int32_t velocity);

    // Moves a ringing string to another note without plucking it again.
    void slide(int string, int midi);

    // Silences a ringing string within a few periods. It stays damped until the
    // next pluck or slide.
    void damp(int string);

    // Overwrites out with the next count samples of every string added together.
    // A string plucked at velocity 1.0 peaks at about 8192.
    void render(int32_t* out, int count);

    // Each setter keeps its value within range. Sustain is the seconds for a note
    // to fall by 60 dB, at least 0.1. Brightness is Q15 between 0 and 1, where 1
    // plucks with unfiltered noise. Damping is Q15 between 0 and 0.25, where higher
    // values make overtones fade faster. Position is where the string is plucked,
    // Q15 between 0 and 0.5 of its length. Sustain applies from the next pluck or
    // slide, damping at once, and the others from the next pluck.
    void set_sustain(float seconds);
    void set_brightness(int32_t q15);
    void set_damping(int32_t q15);
    void set_position(int32_t q15);

    int sample_rate() const { return sample_rate_; }
    float sustain() const { return sustain_; }
    int32_t brightness() const { return brightness_; }
    int32_t damping() const { return damping_; }
    int32_t position() const { return position_; }

private:
    void set_pitch(int string, int midi);
    int32_t noise();

    float sustain_ = 4.0f;
    int32_t brightness_ = to_q15(0.3f);
    int32_t damping_ = to_q15(0.2f);
    int32_t position_ = to_q15(0.22f);

    int sample_rate_ = 48000;
    uint32_t random_ = 2463534242u;
    int16_t buffer_[NUM_STRINGS][BUFFER_SIZE] = {};
    uint32_t delay_[NUM_STRINGS] = {};
    int32_t gain_[NUM_STRINGS] = {};
    uint32_t write_[NUM_STRINGS] = {};
    int32_t previous_[NUM_STRINGS][2] = {};
    // The part of the last gain multiplication that did not fit in a sample.
    int32_t remainder_[NUM_STRINGS] = {};
    // Scratch for building a pluck.
    int32_t noise_[BUFFER_SIZE + 3] = {};
};
