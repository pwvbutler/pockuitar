// The sound page, which changes the volume, the lead level and the tone of the
// strings while playing.
//
// The page opens with shift and the chord page key from any page, and pressing
// that again or enter goes back to playing. A chord that was playing keeps
// playing, so changes can be heard as they are made. 1 to 7 choose a setting,
// up and down change it by a small step and shift up and shift down by a large
// one, and the loop key puts it back to its starting value. 8 strums the chord
// key last played and 9 plays the first note of the scale at the lead level.
//
// Volume sets the output level before soft clipping. The level follows the
// square of the volume, so that steps sound more even, from silence to 0.4 with
// 0.1 at the middle. Lead is the strength of note mode notes and tremolo picks
// compared with a chord string. Warmth is how fast overtones fade as a string
// rings, brightness how sharp each pluck starts, sustain the seconds a note
// takes to fall by 60 dB, pick position where along the string it is plucked,
// and strum gap the time between strings in a strum.
// This file has no hardware dependencies.

#pragma once

#include <cstddef>
#include <cstdint>

#include "core/page.h"
#include "core/string_bank.h"

// The output and lead levels the page starts from, for setting up the player.
constexpr int32_t DEFAULT_OUTPUT_LEVEL = to_q15(0.1f);
constexpr int32_t DEFAULT_LEAD_LEVEL = to_q15(1.5f);

class Controller;

class SoundPage final : public Page {
public:
    static constexpr int NUM_SETTINGS = 7;

    explicit SoundPage(Controller& controller);

    // Lists the settings.
    void open();

    // Each setting's value, in hundredths of the units it is shown in.
    int value(int setting) const { return values_[setting]; }
    // Sets a value, kept within the setting's range, and sends it to the player.
    void set_value(int setting, int value);

    bool handle(const KeyPress& press, bool shifted) override;
    const char* label() const override { return "sound"; }
    void draw(Screen& screen) const override;

private:
    // Sends a setting's value to the player.
    void apply(int setting);
    void show_settings();

    Controller& controller_;
    // Each setting's value in hundredths of the units it is shown in.
    int values_[NUM_SETTINGS] = {};
    // The setting being changed.
    int cursor_ = 0;
};
