#include "core/patterns.h"

#include <initializer_list>

namespace {

constexpr int NUM_PRESETS = 4;

// Builds a pattern of plucks played together. Each step lists the guitar string
// numbers it plucks.
Pattern plucks(std::initializer_list<const char*> steps) {
    Pattern pattern;
    pattern.length = 0;
    for (const char* numbers : steps) {
        Step& step = pattern.steps[pattern.length++];
        for (; *numbers != '\0'; ++numbers) {
            step.strings[string_index(*numbers - '0')] = Articulation::Pluck;
        }
    }
    return pattern;
}

// Builds a pattern of strums across every string, with D for down, U for up and
// a dot for a rest.
Pattern strums(const char* rolls) {
    Pattern pattern;
    pattern.length = 0;
    for (; *rolls != '\0'; ++rolls) {
        Step& step = pattern.steps[pattern.length++];
        if (*rolls != '.') {
            step = full_strum(*rolls == 'D' ? Roll::Down : Roll::Up);
        }
    }
    return pattern;
}

}  // namespace

bool is_rest(const Step& step) {
    for (Articulation articulation : step.strings) {
        if (articulation != Articulation::None) {
            return false;
        }
    }
    return true;
}

Step full_strum(Roll roll) {
    Step step;
    step.roll = roll;
    for (Articulation& articulation : step.strings) {
        articulation = Articulation::Pluck;
    }
    return step;
}

PatternBook::PatternBook(const Pattern* presets, int count) {
    for (int i = 0; i < NUM_SLOTS; ++i) {
        slots_[i] = presets[i < count ? i : 0];
    }
}

bool PatternBook::set_pattern(int slot, const Pattern& pattern) {
    if (pattern.length < 1 || pattern.length > MAX_STEPS) {
        return false;
    }
    slots_[slot] = pattern;
    return true;
}

void PatternBook::assign(int number, int slot) {
    key_slots_[number - 1] = static_cast<uint8_t>((slot % NUM_SLOTS + NUM_SLOTS) % NUM_SLOTS);
}

void PatternBook::save(ByteWriter& out) const {
    for (const Pattern& pattern : slots_) {
        out.u8(pattern.length);
        for (const Step& step : pattern.steps) {
            out.u8(static_cast<uint8_t>(step.roll));
            for (Articulation articulation : step.strings) {
                out.u8(static_cast<uint8_t>(articulation));
            }
        }
    }
    for (uint8_t slot : key_slots_) {
        out.u8(slot);
    }
}

void PatternBook::load(ByteReader& in) {
    for (int slot = 0; slot < NUM_SLOTS; ++slot) {
        Pattern pattern;
        pattern.length = in.u8();
        for (Step& step : pattern.steps) {
            step.roll = static_cast<Roll>(in.u8());
            for (Articulation& articulation : step.strings) {
                articulation = static_cast<Articulation>(in.u8());
            }
        }
        set_pattern(slot, pattern);
    }
    for (int number = 1; number <= NUM_PATTERN_KEYS; ++number) {
        assign(number, in.u8());
    }
}

PatternBook arp_book() {
    const Pattern presets[NUM_PRESETS] = {
        plucks({"6", "3", "2", "1", "4", "3", "2", "3"}),
        plucks({"6", "4", "3", "2", "1", "2", "3", "4"}),
        plucks({"61", "3", "2", "3", "41", "3", "2", "3"}),
        plucks({"6", "2", "4", "3", "5", "2", "4", "3"}),
    };
    return PatternBook(presets, NUM_PRESETS);
}

PatternBook strum_book() {
    const Pattern presets[NUM_PRESETS] = {
        strums("D.DU.UDU"),
        strums("D.D.D.D."),
        strums("D.DUD.DU"),
        strums("DUDUDUDU"),
    };
    return PatternBook(presets, NUM_PRESETS);
}
