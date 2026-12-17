#include "core/string_bank.h"

#include <cmath>

namespace {

constexpr uint32_t MASK = BUFFER_SIZE - 1;
constexpr float LOG2_10 = 3.3219281f;

// The longest delay leaves room for the pluck, which writes the delay plus 3
// samples, and for the read, which looks one sample past the delay. The
// shortest keeps the read behind the write position.
constexpr float MAX_DELAY = static_cast<float>(BUFFER_SIZE - 4);
constexpr float MIN_DELAY = 2.0f;
constexpr float MIN_SUSTAIN = 0.1f;

// Per period loop gain for a damped string.
constexpr int32_t DAMP_GAIN = Q15_ONE / 2;

int32_t clamp(int32_t value, int32_t low, int32_t high) {
    return value < low ? low : (value > high ? high : value);
}

float midi_to_freq(int midi) {
    return 440.0f * std::exp2(static_cast<float>(midi - 69) / 12.0f);
}

}  // namespace

void StringBank::set_sustain(float seconds) {
    sustain_ = seconds > MIN_SUSTAIN ? seconds : MIN_SUSTAIN;
}

void StringBank::set_brightness(int32_t q15) {
    brightness_ = clamp(q15, 0, Q15_ONE);
}

void StringBank::set_damping(int32_t q15) {
    damping_ = clamp(q15, 0, Q15_ONE / 4);
}

void StringBank::set_position(int32_t q15) {
    position_ = clamp(q15, 0, Q15_ONE / 2);
}

void StringBank::init(int sample_rate) {
    sample_rate_ = sample_rate;
    for (int s = 0; s < NUM_STRINGS; ++s) {
        for (int i = 0; i < BUFFER_SIZE; ++i) {
            buffer_[s][i] = 0;
        }
        delay_[s] = 100u << 16;
        gain_[s] = 0;
        write_[s] = 0;
        previous_[s][0] = 0;
        previous_[s][1] = 0;
        remainder_[s] = 0;
    }
}

int32_t StringBank::noise() {
    // Xorshift, returning a value between -32768 and 32767.
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return static_cast<int32_t>(random_ >> 16) - 32768;
}

void StringBank::set_pitch(int string, int midi) {
    const float freq = midi_to_freq(midi);
    // The loop filter adds one sample of delay, so take it off the line length.
    float delay = static_cast<float>(sample_rate_) / freq - 1.0f;
    if (delay > MAX_DELAY) {
        delay = MAX_DELAY;
    } else if (delay < MIN_DELAY) {
        delay = MIN_DELAY;
    }
    delay_[string] = static_cast<uint32_t>(delay * 65536.0f);
    // Per period loop gain that gives a 60 dB fall over the sustain time.
    const float gain = std::exp2(-3.0f * LOG2_10 / (freq * sustain_));
    const int32_t q15 = to_q15(gain);
    gain_[string] = q15 < Q15_ONE ? q15 : Q15_ONE - 1;
}

void StringBank::slide(int string, int midi) {
    set_pitch(string, midi);
}

void StringBank::damp(int string) {
    gain_[string] = DAMP_GAIN;
}

void StringBank::pluck(int string, int midi, int32_t velocity) {
    set_pitch(string, midi);
    // The peak the pluck is scaled to, which fits in 16 bits for any velocity.
    const int32_t target = clamp(velocity, 0, VELOCITY_MAX - 1) >> VELOCITY_HEADROOM_SHIFT;
    previous_[string][0] = 0;
    previous_[string][1] = 0;

    const int32_t delay = static_cast<int32_t>(delay_[string] >> 16);
    const int32_t length = delay + 3;

    // One period of lowpassed noise. Lower brightness gives a softer attack.
    int32_t smoothed = 0;
    for (int32_t j = 0; j < length; ++j) {
        smoothed += (brightness_ * (noise() - smoothed)) >> 15;
        noise_[j] = smoothed;
    }

    // Plucking at a fraction of the string length cancels the harmonics that
    // have a node there. Subtracting a copy shifted by that fraction of the
    // period applies the same comb filter to the excitation.
    int32_t offset = (position_ * delay) >> 15;
    if (offset < 1) {
        offset = 1;
    }
    auto shaped = [&](int32_t j) {
        int32_t from = j - offset;
        if (from < 0) {
            from += length;
        }
        return noise_[j] - noise_[from];
    };

    int32_t total = 0;
    for (int32_t j = 0; j < length; ++j) {
        total += shaped(j);
    }
    const int32_t mean = total / length;

    // Remove the DC offset and scale so every pluck has the same peak level.
    int32_t peak = 1;
    for (int32_t j = 0; j < length; ++j) {
        int32_t value = shaped(j) - mean;
        if (value < 0) {
            value = -value;
        }
        if (value > peak) {
            peak = value;
        }
    }
    const int32_t scale = (target << 15) / peak;

    // Write into the samples behind the write position, which are the ones the
    // next period reads.
    const uint32_t start = write_[string] - static_cast<uint32_t>(length);
    for (int32_t j = 0; j < length; ++j) {
        const int32_t value = ((shaped(j) - mean) * scale) >> 15;
        buffer_[string][(start + static_cast<uint32_t>(j)) & MASK] = static_cast<int16_t>(value);
    }
}

void StringBank::render(int32_t* out, int count) {
    for (int i = 0; i < count; ++i) {
        out[i] = 0;
    }

    // The loop filter has taps damping, 1 - 2 * damping, damping. Being symmetric
    // it delays every frequency by exactly one sample, so tuning holds at any damping.
    const int32_t edge = damping_;
    const int32_t centre = Q15_ONE - 2 * edge;

    for (int s = 0; s < NUM_STRINGS; ++s) {
        int16_t* buf = buffer_[s];
        const uint32_t whole = delay_[s] >> 16;
        const int32_t frac = static_cast<int32_t>((delay_[s] >> 1) & 0x7FFF);
        const int32_t gain = gain_[s];
        uint32_t w = write_[s];
        uint32_t r = (w - whole) & MASK;
        int32_t p1 = previous_[s][0];
        int32_t p2 = previous_[s][1];
        int32_t remainder = remainder_[s];

        for (int i = 0; i < count; ++i) {
            // Read at a fractional delay by interpolating between neighbouring samples.
            const int32_t a = buf[r];
            const int32_t b = buf[(r - 1) & MASK];
            // Rounding to nearest, since flooring would add a small constant offset each pass.
            const int32_t y = a + (((b - a) * frac + 16384) >> 15);
            const int32_t filtered = (edge * (y + p2) + centre * p1 + 16384) >> 15;
            // The gain is a little under 1, so a quiet sample would round back to
            // itself and never fade. Carrying the remainder to the next sample makes
            // the average gain exact.
            const int32_t scaled = filtered * gain + remainder;
            const int32_t stored = scaled >> 15;
            remainder = scaled - (stored << 15);
            buf[w] = static_cast<int16_t>(stored);
            p2 = p1;
            p1 = y;
            out[i] += y;
            w = (w + 1) & MASK;
            r = (r + 1) & MASK;
        }

        write_[s] = w;
        previous_[s][0] = p1;
        previous_[s][1] = p2;
        remainder_[s] = remainder;
    }
}
