// The scale page, which chooses and edits the scale that note mode plays.
//
// The page opens by pressing the note key while already playing in note mode,
// and pressing it again or enter goes back to playing. In the scale view 1 to 9
// choose the scale the number keys play and shift 1 to 9 open a slot in the edit
// view. Up and down change the octave, and shift up and shift down the tempo.
//
// The edit view shows the nine notes of a copy of the slot's scale. 4 and 6
// move between them, 8 and 2 move a note up or down a semitone, and the loop key
// puts back the slot's built in notes. Shift enter saves the copy and goes back
// to the scale view, and stop goes back without saving. Leaving the page any
// other way saves the copy. This file has no hardware dependencies.

#pragma once

#include "core/chords.h"
#include "core/page.h"

class Controller;

class ScalePage final : public Page {
public:
    explicit ScalePage(Controller& controller) : controller_(controller) {}

    // Opens the scale view and lists the scales.
    void open();
    // Whether a scale is being edited.
    bool editing() const { return view_ == View::Edit; }

    bool handle(const KeyPress& press, bool shifted) override;
    const char* label() const override { return "scale"; }
    void draw(Screen& screen) const override;
    bool leave() override;

private:
    enum class View { Scales, Edit };

    bool handle_scales(const KeyPress& press, bool shifted);
    bool handle_edit(const KeyPress& press, bool shifted);
    void open_edit(int slot);
    void close_edit(bool save);
    void show_scales();
    void show_edit();

    Controller& controller_;
    View view_ = View::Scales;
    // The slot being edited, the copy of its nine notes, and the note being edited.
    int slot_ = 0;
    ScaleNotes draft_ = {};
    int cursor_ = 0;
};
