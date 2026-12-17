// Turns the string bank's mix into 16 bit samples, rounding off loud peaks with
// a tanh curve.
//
// The curve is a table built by init, so process uses no floating point. This
// file has no hardware dependencies.

#pragma once

#include <cstdint>

class SoftClip {
public:
    // Level scales the mix before clipping, where a level of 1 puts a string
    // plucked at velocity 1.0 at 1 on the curve. Kept between 0 and 1.
    void init(float level);

    // Changes the level, given as Q15, without rebuilding the table.
    void set_level(int32_t q15);

    int16_t process(int32_t mix) const;

private:
    // Table entries for each unit of the curve's input, and the input where it ends.
    static constexpr int STEPS = 256;
    static constexpr int RANGE = 4;

    int16_t table_[STEPS * RANGE + 1] = {};
    // Table positions for each step of the mix, in Q16.
    uint32_t scale_ = 0;
    int32_t limit_ = 0;
};
