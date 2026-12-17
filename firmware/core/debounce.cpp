#include "core/debounce.h"

KeyChanges Debouncer::update(uint32_t sample) {
    KeyChanges changes;
    for (int key = 0; key < NUM_KEYS; ++key) {
        const uint32_t bit = 1u << key;
        if ((sample & bit) == (down_ & bit)) {
            count_[key] = 0;
        } else if (++count_[key] == DEBOUNCE_SAMPLES) {
            count_[key] = 0;
            down_ ^= bit;
            (down_ & bit ? changes.pressed : changes.released) |= bit;
        }
    }
    return changes;
}
