// The chord page, which edits voicings and changes the key.
//
// In its pick view a number picks a chord, strums it and opens the edit view.
// Up and down change the key, shift and a number make that key's chord the
// root, and the chord page key moves to the next preset. Enter goes back to
// playing. Playing stops when the page opens.
//
// In the edit view the number keys change the picked chord's shape, laid out
// like the arrows on a numpad. 4 and 6 choose a string, 8 and 2 move its fret,
// and up and down move the whole shape along the neck. 5 strums the chord, the
// loop key mutes or unmutes the chosen string, shift loop puts back the
// preset's shape, and enter goes back to the pick view. This file has no
// hardware dependencies.

#pragma once

#include "core/guitar.h"
#include "core/page.h"

class Controller;

class ChordPage final : public Page {
public:
    explicit ChordPage(Controller& controller) : controller_(controller) {}

    // Stops playing, opens the pick view and lists the chords.
    void open();

    bool handle(const KeyPress& press, bool shifted) override;
    const char* label() const override { return "chord page"; }
    void draw(Screen& screen) const override;

private:
    enum class View { Pick, Edit };

    bool handle_pick(const KeyPress& press, bool shifted);
    bool handle_edit(const KeyPress& press, bool shifted);
    void strum();
    void pluck_string();
    void show_chords();
    void show_edit();

    Controller& controller_;
    View view_ = View::Pick;
    // The key picked in the pick view, its scale degree, and the string being edited.
    int number_ = 1;
    int degree_ = 0;
    int string_ = NUM_STRINGS - 1;
};
