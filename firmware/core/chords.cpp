#include "core/chords.h"

#include <cstdio>

namespace {

// MIDI note of each open string, ordered low E to high E.
constexpr int OPEN_STRINGS[NUM_STRINGS] = {40, 45, 50, 55, 59, 64};

constexpr const char* NOTE_NAMES[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                        "F#", "G",  "G#", "A",  "A#", "B"};

// Semitones above the key for each scale degree, and the chord built on it.
constexpr int DEGREE_STEPS[NUM_DEGREES] = {0, 2, 4, 5, 7, 9, 11};
constexpr const char* DEGREE_SUFFIXES[NUM_DEGREES] = {"", "m", "m", "", "", "m", "dim"};
// Whether each of those chords is major.
constexpr bool DEGREE_MAJOR[NUM_DEGREES] = {true, false, false, true, true, false, false};

// Name of the key when number key 1 plays each degree of the major key.
constexpr const char* MODE_NAMES[NUM_DEGREES] = {"major",      "dorian", "phrygian", "lydian",
                                                 "mixolydian", "minor",  "locrian"};

// Voicings of the seven chords of C major.
constexpr int8_t X = MUTED;
constexpr const char* PRESET_NAMES[NUM_PRESETS] = {"open", "barre"};
constexpr Shape PRESETS[NUM_PRESETS][NUM_DEGREES] = {
    {
        Shape{X, 3, 2, 0, 1, 0},
        Shape{X, X, 0, 2, 3, 1},
        Shape{0, 2, 2, 0, 0, 0},
        Shape{1, 3, 3, 2, 1, 1},
        Shape{3, 2, 0, 0, 0, 3},
        Shape{X, 0, 2, 2, 1, 0},
        Shape{X, 2, 3, 4, 3, X},
    },
    {
        Shape{X, 3, 5, 5, 5, 3},
        Shape{X, 5, 7, 7, 6, 5},
        Shape{X, 7, 9, 9, 8, 7},
        Shape{1, 3, 3, 2, 1, 1},
        Shape{3, 5, 5, 4, 3, 3},
        Shape{5, 7, 7, 5, 5, 5},
        Shape{7, 8, 9, 7, X, X},
    },
};

// MIDI note of the first scale note in C major.
constexpr int SCALE_START = 48;

// Range of single notes, from the open low E to the highest fret on the high E.
constexpr int LOWEST_NOTE = OPEN_STRINGS[0];
constexpr int HIGHEST_NOTE = OPEN_STRINGS[NUM_STRINGS - 1] + MAX_FRET;

constexpr int MAX_SCALE_STEPS = 7;

// One octave of a scale, in semitones above its tonic.
struct Scale {
    const char* name;
    int size;
    int8_t steps[MAX_SCALE_STEPS];
};

// The first slot follows the root and plays the major scale counted up from it.
constexpr Scale MODE_SCALES[NUM_DEGREES] = {
    {"major", 7, {0, 2, 4, 5, 7, 9, 11}},
    {"dorian", 7, {0, 2, 3, 5, 7, 9, 10}},
    {"phrygian", 7, {0, 1, 3, 5, 7, 8, 10}},
    {"lydian", 7, {0, 2, 4, 6, 7, 9, 11}},
    {"mixolydian", 7, {0, 2, 4, 5, 7, 9, 10}},
    {"minor", 7, {0, 2, 3, 5, 7, 8, 10}},
    {"locrian", 7, {0, 1, 3, 5, 6, 8, 10}},
};
// Slots with two entries use the first when the root chord is major and the
// second otherwise.
constexpr Scale PENTATONIC_SCALES[2] = {
    {"major pentatonic", 5, {0, 2, 4, 7, 9}},
    {"minor pentatonic", 5, {0, 3, 5, 7, 10}},
};
constexpr Scale BLUES_SCALES[2] = {
    {"major blues", 6, {0, 2, 3, 4, 7, 9}},
    {"minor blues", 6, {0, 3, 5, 6, 7, 10}},
};
constexpr Scale FIXED_SCALES[] = {
    {"dorian", 7, {0, 2, 3, 5, 7, 9, 10}},
    {"mixolydian", 7, {0, 2, 4, 5, 7, 9, 10}},
    {"harmonic minor", 7, {0, 2, 3, 5, 7, 8, 11}},
    {"melodic minor", 7, {0, 2, 3, 5, 7, 9, 11}},
    {"phrygian dominant", 7, {0, 1, 4, 5, 7, 8, 10}},
    {"lydian", 7, {0, 2, 4, 6, 7, 9, 11}},
};

struct Slot {
    const Scale* variants;
    int size;
};

constexpr Slot SLOTS[NUM_SCALES] = {
    {MODE_SCALES, NUM_DEGREES}, {PENTATONIC_SCALES, 2}, {BLUES_SCALES, 2},
    {&FIXED_SCALES[0], 1},      {&FIXED_SCALES[1], 1},  {&FIXED_SCALES[2], 1},
    {&FIXED_SCALES[3], 1},      {&FIXED_SCALES[4], 1},  {&FIXED_SCALES[5], 1},
};

int lowest(const ScaleNotes& notes) {
    int result = notes[0];
    for (int note : notes) {
        result = note < result ? note : result;
    }
    return result;
}

int highest(const ScaleNotes& notes) {
    int result = notes[0];
    for (int note : notes) {
        result = note > result ? note : result;
    }
    return result;
}

}  // namespace

void note_name(int midi, char* out, std::size_t size) {
    std::snprintf(out, size, "%s%d", NOTE_NAMES[midi % 12], midi / 12 - 1);
}

const char* pitch_name(int midi) {
    return NOTE_NAMES[midi % 12];
}

void format_frets(const Shape& shape, char* out) {
    for (int s = 0; s < NUM_STRINGS; ++s) {
        if (shape[s] == MUTED) {
            std::snprintf(&out[s * 3], 4, "  x");
        } else {
            std::snprintf(&out[s * 3], 4, "%3d", shape[s]);
        }
    }
}

int string_note(const Shape& shape, int string) {
    return shape[string] == MUTED ? NO_NOTE : OPEN_STRINGS[string] + shape[string];
}

int bass_string(const Shape& shape) {
    int string = 0;
    while (string < NUM_STRINGS - 1 && shape[string] == MUTED) {
        ++string;
    }
    return string;
}

int top_string(const Shape& shape) {
    int string = NUM_STRINGS - 1;
    while (string > 0 && shape[string] == MUTED) {
        --string;
    }
    return string;
}

int place_note(int midi) {
    if (midi < OPEN_STRINGS[0]) {
        return 0;
    }
    for (int string = 0; string < NUM_STRINGS; ++string) {
        const int fret = midi - OPEN_STRINGS[string];
        if (fret >= 0 && fret <= MAX_NOTE_FRET) {
            return string;
        }
    }
    return NUM_STRINGS - 1;
}

int key_offset(int key) {
    return key <= 6 ? key : key - 12;
}

Shape transpose(const Shape& shape, int offset) {
    Shape moved = shape;
    bool open = false;
    int low = INT8_MAX;
    for (int s = 0; s < NUM_STRINGS; ++s) {
        if (shape[s] == MUTED) {
            continue;
        }
        open = open || shape[s] == 0;
        moved[s] = static_cast<int8_t>(shape[s] + offset);
        low = moved[s] < low ? moved[s] : low;
    }
    if (open) {
        return moved;
    }
    int shift = 0;
    while (low + shift < 1) {
        shift += 12;
    }
    while (low + shift > 12) {
        shift -= 12;
    }
    for (int8_t& fret : moved) {
        if (fret != MUTED) {
            fret = static_cast<int8_t>(fret + shift);
        }
    }
    return moved;
}

int ChordBook::degree_for_key(int number) const {
    return (number - 1 + root_) % NUM_DEGREES;
}

void ChordBook::chord_name(int degree, char* out, std::size_t size) const {
    const int root = (key_ + DEGREE_STEPS[degree]) % 12;
    std::snprintf(out, size, "%s%s", NOTE_NAMES[root], DEGREE_SUFFIXES[degree]);
}

void ChordBook::key_name(char* out, std::size_t size) const {
    const int note = (key_ + DEGREE_STEPS[root_]) % 12;
    std::snprintf(out, size, "%s %s", NOTE_NAMES[note], MODE_NAMES[root_]);
}

const char* ChordBook::preset_name() const {
    return PRESET_NAMES[preset_];
}

Shape ChordBook::base_shape(int degree) const {
    return edited_[degree] ? edits_[degree] : PRESETS[preset_][degree];
}

Shape ChordBook::shape(int degree) const {
    return transpose(base_shape(degree), key_offset(key_));
}

int ChordBook::note_for_key(int number) const {
    return scale_note(scale_notes(scale_)[number - 1]);
}

int ChordBook::scale_note(int offset) const {
    return tonic() + offset + 12 * octave_;
}

void ChordBook::note_range(int* low, int* high) const {
    const ScaleNotes notes = scale_notes(scale_);
    *low = scale_note(lowest(notes));
    *high = scale_note(highest(notes));
}

int ChordBook::tonic() const {
    return SCALE_START + key_offset(key_) + DEGREE_STEPS[root_];
}

// True if at least one key plays a note within the range of the guitar.
bool ChordBook::reaches_neck(int octave) const {
    const ScaleNotes notes = scale_notes(scale_);
    const int low = tonic() + lowest(notes) + 12 * octave;
    const int high = tonic() + highest(notes) + 12 * octave;
    return low <= HIGHEST_NOTE && high >= LOWEST_NOTE;
}

bool ChordBook::change_octave(int octaves) {
    if (!reaches_neck(octave_ + octaves)) {
        return false;
    }
    octave_ += octaves;
    return true;
}

// Moves by single octaves until a note is on the neck. Notes span less than the
// neck, so moving toward it always ends in range.
void ChordBook::fit_octave() {
    while (!reaches_neck(octave_)) {
        const int high = tonic() + highest(scale_notes(scale_)) + 12 * octave_;
        octave_ += high < LOWEST_NOTE ? 1 : -1;
    }
}

int ChordBook::scale_variant(int slot) const {
    if (SLOTS[slot].size == NUM_DEGREES) {
        return root_;
    }
    if (SLOTS[slot].size == 2) {
        return DEGREE_MAJOR[root_] ? 0 : 1;
    }
    return 0;
}

const char* ChordBook::scale_name(int slot) const {
    return SLOTS[slot].variants[scale_variant(slot)].name;
}

// The notes climb the scale from the tonic and carry on into the next octaves.
ScaleNotes ChordBook::built_in_scale(int slot) const {
    const Scale& scale = SLOTS[slot].variants[scale_variant(slot)];
    ScaleNotes notes;
    for (int i = 0; i < NUM_NUMBER_KEYS; ++i) {
        notes[i] = static_cast<int8_t>(scale.steps[i % scale.size] + 12 * (i / scale.size));
    }
    return notes;
}

ScaleNotes ChordBook::scale_notes(int slot) const {
    const int variant = scale_variant(slot);
    return scale_edited_[slot][variant] ? scale_edits_[slot][variant] : built_in_scale(slot);
}

bool ChordBook::is_scale_edited(int slot) const {
    return scale_edited_[slot][scale_variant(slot)];
}

void ChordBook::set_scale(int slot) {
    scale_ = slot;
    fit_octave();
}

void ChordBook::store_scale(int slot, const ScaleNotes& notes) {
    const int variant = scale_variant(slot);
    scale_edited_[slot][variant] = notes != built_in_scale(slot);
    scale_edits_[slot][variant] = notes;
    fit_octave();
}

void ChordBook::change_key(int semitones) {
    key_ = ((key_ + semitones) % 12 + 12) % 12;
    fit_octave();
}

void ChordBook::set_root(int number) {
    root_ = degree_for_key(number);
    fit_octave();
}

void ChordBook::set_preset(int preset) {
    preset_ = preset;
}

void ChordBook::next_preset() {
    set_preset((preset_ + 1) % NUM_PRESETS);
}

bool ChordBook::move_fret(int degree, int string, int frets) {
    Shape shape = base_shape(degree);
    const int fret = shape[string] == MUTED ? unmuted_fret(degree, string) : shape[string] + frets;
    if (fret < MIN_FRET || fret > MAX_FRET) {
        return false;
    }
    shape[string] = static_cast<int8_t>(fret);
    store(degree, shape);
    return true;
}

bool ChordBook::move_shape(int degree, int frets) {
    Shape shape = base_shape(degree);
    for (int8_t& fret : shape) {
        if (fret == MUTED) {
            continue;
        }
        const int moved = fret + frets;
        if (moved < MIN_FRET || moved > MAX_FRET) {
            return false;
        }
        fret = static_cast<int8_t>(moved);
    }
    store(degree, shape);
    return true;
}

bool ChordBook::toggle_mute(int degree, int string) {
    Shape shape = base_shape(degree);
    if (shape[string] == MUTED) {
        shape[string] = static_cast<int8_t>(unmuted_fret(degree, string));
    } else {
        int sounding = 0;
        for (int8_t fret : shape) {
            sounding += fret != MUTED ? 1 : 0;
        }
        if (sounding == 1) {
            return false;
        }
        shape[string] = MUTED;
    }
    store(degree, shape);
    return true;
}

// A string comes back at the preset's fret, or open if the preset mutes it too.
int ChordBook::unmuted_fret(int degree, int string) const {
    const int8_t fret = PRESETS[preset_][degree][string];
    return fret == MUTED ? 0 : fret;
}

void ChordBook::store(int degree, const Shape& shape) {
    edits_[degree] = shape;
    edited_[degree] = true;
}

void ChordBook::save(ByteWriter& out) const {
    out.u8(static_cast<uint8_t>(key_));
    out.u8(static_cast<uint8_t>(root_));
    out.u8(static_cast<uint8_t>(static_cast<int8_t>(octave_)));
    out.u8(static_cast<uint8_t>(preset_));
    out.u8(static_cast<uint8_t>(scale_));
    for (int degree = 0; degree < NUM_DEGREES; ++degree) {
        out.u8(edited_[degree]);
        for (int8_t fret : edits_[degree]) {
            out.u8(static_cast<uint8_t>(fret));
        }
    }
    for (int slot = 0; slot < NUM_SCALES; ++slot) {
        for (int variant = 0; variant < NUM_DEGREES; ++variant) {
            out.u8(scale_edited_[slot][variant]);
            for (int8_t note : scale_edits_[slot][variant]) {
                out.u8(static_cast<uint8_t>(note));
            }
        }
    }
}

void ChordBook::load(ByteReader& in) {
    key_ = in.u8() % 12;
    root_ = in.u8() % NUM_DEGREES;
    octave_ = static_cast<int8_t>(in.u8());
    preset_ = in.u8() % NUM_PRESETS;
    scale_ = in.u8() % NUM_SCALES;
    for (int degree = 0; degree < NUM_DEGREES; ++degree) {
        edited_[degree] = in.u8() != 0;
        for (int8_t& fret : edits_[degree]) {
            fret = static_cast<int8_t>(in.u8());
        }
    }
    for (int slot = 0; slot < NUM_SCALES; ++slot) {
        for (int variant = 0; variant < NUM_DEGREES; ++variant) {
            scale_edited_[slot][variant] = in.u8() != 0;
            for (int8_t& note : scale_edits_[slot][variant]) {
                note = static_cast<int8_t>(in.u8());
            }
        }
    }
    fit_octave();
}
