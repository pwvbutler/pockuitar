// Arpeggio and strum patterns kept in numbered slots, with each chord key
// pointing at one slot.
//
// A pattern is a list of steps, and arpeggio and strum patterns share one kind
// of step. roll says how the step's strings are played: Together plucks them all
// at once, and Down or Up strums them one after another from the low or the high
// side. strings holds how each string is played, or None for a string the step
// leaves alone. It is ordered like a chord shape, from the low E to the high E.
// A step with no strings is a rest, which plays nothing and lets the strings ring.
//
// Elsewhere strings are numbered like a guitar, with 1 the high E and 6 the low
// E. A pattern has between 1 and MAX_STEPS steps. Slots count from 0 and chord
// keys from 1, and callers keep both within range. This file has no hardware
// dependencies.

#pragma once

#include <cstdint>

#include "core/bytes.h"
#include "core/guitar.h"

enum class Articulation : uint8_t { None, Pluck, Hammer, Pull };
enum class Roll : uint8_t { Together, Down, Up };

struct Step {
    Roll roll = Roll::Together;
    Articulation strings[NUM_STRINGS] = {};
};

constexpr int NUM_SLOTS = 9;
constexpr int NUM_PATTERN_KEYS = 9;
constexpr int MAX_STEPS = 16;

struct Pattern {
    uint8_t length = 1;
    Step steps[MAX_STEPS] = {};
};

// The index in a chord shape of a guitar string number.
constexpr int string_index(int number) {
    return NUM_STRINGS - number;
}

bool is_rest(const Step& step);

// A strum across every string, plucking each.
Step full_strum(Roll roll);

// The pattern slots and which slot each chord key plays. The first slots start
// with the presets and the rest start as copies of the first.
class PatternBook {
public:
    PatternBook(const Pattern* presets, int count);

    int slot_for_key(int number) const { return key_slots_[number - 1]; }
    const Pattern& pattern(int slot) const { return slots_[slot]; }
    const Pattern& pattern_for_key(int number) const { return slots_[slot_for_key(number)]; }
    // Replaces the pattern in a slot. Returns false if its length is out of range.
    bool set_pattern(int slot, const Pattern& pattern);
    // Points a chord key at a slot, wrapping slots that are out of range.
    void assign(int number, int slot);

    // Every slot and the slot of each chord key, as SAVED_SIZE bytes.
    static constexpr int SAVED_SIZE = NUM_SLOTS * (1 + MAX_STEPS * (1 + NUM_STRINGS)) + NUM_PATTERN_KEYS;
    void save(ByteWriter& out) const;
    void load(ByteReader& in);

private:
    Pattern slots_[NUM_SLOTS];
    uint8_t key_slots_[NUM_PATTERN_KEYS] = {};
};

PatternBook arp_book();
PatternBook strum_book();
