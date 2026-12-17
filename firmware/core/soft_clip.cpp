#include "core/soft_clip.h"

#include <cmath>

namespace {

// The mix value of a string plucked at velocity 1.0.
constexpr int32_t STRING_PEAK = 8192;

}  // namespace

void SoftClip::init(float level) {
    level = level < 0.0f ? 0.0f : (level > 1.0f ? 1.0f : level);
    for (int i = 0; i <= STEPS * RANGE; ++i) {
        table_[i] = static_cast<int16_t>(32767.0f * std::tanh(static_cast<float>(i) / STEPS) + 0.5f);
    }
    set_level(static_cast<int32_t>(level * 32768.0f + 0.5f));
}

void SoftClip::set_level(int32_t q15) {
    constexpr int32_t ONE = 32768;
    q15 = q15 < 0 ? 0 : (q15 > ONE ? ONE : q15);
    // Table steps per unit of the mix, in Q16.
    constexpr int32_t MIX_PER_SCALE = ONE / (STEPS * 65536 / STRING_PEAK);
    scale_ = static_cast<uint32_t>((q15 + MIX_PER_SCALE / 2) / MIX_PER_SCALE);
    // The largest mix that stays inside the table.
    limit_ = scale_ == 0 ? 0 : static_cast<int32_t>((static_cast<uint32_t>(STEPS * RANGE) << 16) / scale_);
}

int16_t SoftClip::process(int32_t mix) const {
    int32_t size = mix < 0 ? -mix : mix;
    size = size > limit_ ? limit_ : size;
    const uint32_t position = static_cast<uint32_t>(size) * scale_;
    const uint32_t index = position >> 16;
    int32_t value = table_[index];
    if (index < STEPS * RANGE) {
        value += ((table_[index + 1] - value) * static_cast<int32_t>((position >> 1) & 0x7FFF)) >> 15;
    }
    return static_cast<int16_t>(mix < 0 ? -value : value);
}
