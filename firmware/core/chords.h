// Chord voicings and scale notes for any major key, with any of its chords as
// the root.
//
// Shapes are stored as they would be played in C major and moved to other keys
// like a capo: every string, open ones included, moves by the same number of
// frets. Keys below C give negative frets, which tune the strings down.
//
// Scales are stored as the nine notes keys 1 to 9 play, in semitones above the
// tonic, which is the root of the chord that key 1 plays.
//
// Scale degrees, strings and slots count from 0, and number keys count from 1.
// Callers keep them within range. This file has no hardware dependencies.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "core/bytes.h"
#include "core/guitar.h"

// The fret of a string that is not played.
constexpr int8_t MUTED = -128;
// The note of a muted string.
constexpr int NO_NOTE = -1;

// Frets ordered low E to high E.
using Shape = std::array<int8_t, NUM_STRINGS>;

constexpr int NUM_DEGREES = 7;
// Number of keys that play chords or notes.
constexpr int NUM_NUMBER_KEYS = 9;
constexpr int NUM_PRESETS = 2;
constexpr int NUM_SCALES = 9;

// The nine notes of a scale in semitones above the tonic.
using ScaleNotes = std::array<int8_t, NUM_NUMBER_KEYS>;

// Highest fret a single note is placed on before moving to the next string up.
constexpr int MAX_NOTE_FRET = 4;

// Range of an edited scale note in semitones above the tonic.
constexpr int SCALE_NOTE_LOW = -12;
constexpr int SCALE_NOTE_HIGH = 24;

// Range of frets an edited shape may use, before moving to the key.
constexpr int MIN_FRET = 0;
constexpr int MAX_FRET = 20;

// Buffer sizes that hold any name, with its terminator.
constexpr std::size_t NOTE_NAME_SIZE = 8;
constexpr std::size_t CHORD_NAME_SIZE = 8;
constexpr std::size_t KEY_NAME_SIZE = 16;

void note_name(int midi, char* out, std::size_t size);
// The note's name without its octave.
const char* pitch_name(int midi);

// A buffer that holds the frets of a shape as text, with its terminator.
constexpr std::size_t FRETS_SIZE = NUM_STRINGS * 3 + 1;

// Writes each fret in three columns, ordered low E to high E, with x for a muted
// string.
void format_frets(const Shape& shape, char* out);

// Returns the MIDI note sounded on a string, or NO_NOTE if it is muted.
int string_note(const Shape& shape, int string);

// Return the lowest and highest strings that are not muted. A shape always has
// at least one.
int bass_string(const Shape& shape);
int top_string(const Shape& shape);

// Returns the lowest string that can play the note at or below MAX_NOTE_FRET.
// Notes below the open low E go on the low E string, tuned down, and notes too
// high for the other strings go on the high E string.
int place_note(int midi);

// Returns how many frets a C shape moves for a key, between -5 and 6.
int key_offset(int key);

// Moves a shape by offset frets. A shape with no open strings is kept between
// frets 1 and 12 at its lowest note, so it never needs tuning down and never
// climbs out of reach.
Shape transpose(const Shape& shape, int offset);

// The chords and notes that keys 1 to 9 play.
//
// Edits are stored per scale degree in C, so they keep their shape through key
// changes and the same chord edits the same way whichever number plays it.
// Keys 8 and 9 repeat the first two chords. Notes come from the current scale
// slot and are moved by whole octaves, as long as at least one key still plays a
// note within the range of the guitar. Scale edits are stored per slot, and per
// variant for the slots that follow the root.
class ChordBook {
public:
    int key() const { return key_; }
    // The degree of the major key that number key 1 plays.
    int root() const { return root_; }
    int octave() const { return octave_; }
    int preset() const { return preset_; }
    int scale() const { return scale_; }

    int degree_for_key(int number) const;
    void chord_name(int degree, char* out, std::size_t size) const;
    void key_name(char* out, std::size_t size) const;
    const char* preset_name() const;

    // The shape in C, the edited one if there is one.
    Shape base_shape(int degree) const;
    // The shape moved to the current key.
    Shape shape(int degree) const;
    // The shape that a number key plays.
    Shape shape_for_key(int number) const { return shape(degree_for_key(number)); }

    // The MIDI note for a number key in the current scale and octave.
    int note_for_key(int number) const;
    // The MIDI note offset semitones above the tonic, in the current octave.
    int scale_note(int offset) const;
    // The lowest and highest MIDI notes the keys play.
    void note_range(int* low, int* high) const;
    // Moves the notes by octaves. Returns false if no key would play a note on the neck.
    bool change_octave(int octaves);

    const char* scale_name(int slot) const;
    // The slot's nine notes before any edit.
    ScaleNotes built_in_scale(int slot) const;
    // The nine notes of a slot, the edited ones if there are any.
    ScaleNotes scale_notes(int slot) const;
    bool is_scale_edited(int slot) const;
    void set_scale(int slot);
    // Keeps notes as the slot's scale, dropping the edit if they match the built in notes.
    void store_scale(int slot, const ScaleNotes& notes);

    void change_key(int semitones);
    // Makes the chord that a number key plays the one that key 1 plays.
    void set_root(int number);
    // Uses a preset for every chord that has not been edited.
    void set_preset(int preset);
    void next_preset();

    bool is_edited(int degree) const { return edited_[degree]; }
    void reset(int degree) { edited_[degree] = false; }
    // Moves one string's fret, unmuting it first if it is muted. Returns false
    // at the end of the range.
    bool move_fret(int degree, int string, int frets);
    // Moves every sounding string along the neck. Returns false at the end of the range.
    bool move_shape(int degree, int frets);
    // Mutes or unmutes a string. Returns false rather than mute the last sounding string.
    bool toggle_mute(int degree, int string);

    // The key, the choices made and every edit, as SAVED_SIZE bytes.
    static constexpr std::size_t SAVED_SIZE =
        5 + NUM_DEGREES * (NUM_STRINGS + 1) + NUM_SCALES * NUM_DEGREES * (NUM_NUMBER_KEYS + 1);
    void save(ByteWriter& out) const;
    void load(ByteReader& in);

private:
    int tonic() const;
    bool reaches_neck(int octave) const;
    void fit_octave();
    int scale_variant(int slot) const;
    int unmuted_fret(int degree, int string) const;
    void store(int degree, const Shape& shape);

    int key_ = 0;
    int root_ = 0;
    int octave_ = 0;
    int preset_ = 0;
    int scale_ = 0;
    Shape edits_[NUM_DEGREES] = {};
    bool edited_[NUM_DEGREES] = {};
    ScaleNotes scale_edits_[NUM_SCALES][NUM_DEGREES] = {};
    bool scale_edited_[NUM_SCALES][NUM_DEGREES] = {};
};
