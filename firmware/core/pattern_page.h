// The arp and strum pages, which choose and edit the patterns of one mode.
//
// The page opens by pressing the arp or strum key while already playing in that
// mode, and pressing it again or enter goes back to playing. The pattern view
// lists the nine pattern slots of that mode and keeps playing the chord key last
// played. 1 to 9 open a slot in the step view, and shift 1 to 9 point the chord
// key last played at a slot. Up and down change the tempo by one beat per
// minute, and shift up and shift down by the controller's larger tempo step.
//
// The step view edits a copy of the slot's pattern one step at a time, starting
// at the first step, and playing stops while it is open. In strum mode up and
// down set the step's strum direction and 1 to 6 choose the strings it hits. A
// rest that is given a direction hits the strings of the strum before it. In arp
// mode 1 to 6 cycle a string through pluck, hammer on, pull off and off. Enter
// moves to the next step, adding a rest at the end of the pattern. Shift 6 and
// shift 4 move to the next and previous step, wrapping around without adding
// steps. The loop key makes the step a rest and shift loop deletes it. 8 starts
// or stops looping the copy on the chord. 9 opens the copy view, where 1 to 9
// point those chords at the slot, loop points every chord at it, and enter goes
// back to the step view. Shift enter saves the copy into the slot and goes back
// to the pattern view, and stop in either view goes back without saving. Leaving
// the page any other way saves the copy. This file has no hardware dependencies.

#pragma once

#include "core/page.h"
#include "core/patterns.h"
#include "core/player.h"

class Controller;

class PatternPage final : public Page {
public:
    explicit PatternPage(Controller& controller) : controller_(controller) {}

    // Opens the pattern view for strum or arp mode and lists the slots.
    void open(Mode mode);

    bool handle(const KeyPress& press, bool shifted) override;
    const char* label() const override;
    void draw(Screen& screen) const override;
    bool leave() override;

private:
    enum class View { Patterns, Steps, Copy };

    bool handle_patterns(const KeyPress& press, bool shifted);
    bool handle_steps(const KeyPress& press, bool shifted);
    bool handle_copy(const KeyPress& press);
    void open_steps(int slot);
    void close_steps(bool save);
    PatternBook& book() const;
    void cycle_arp_string(int number);
    bool toggle_strum_string(int number);
    void set_direction(Roll roll);
    void delete_step();
    void preview_step();
    void play_draft();
    void show_patterns();
    void show_steps();
    void show_copy();

    Controller& controller_;
    View view_ = View::Patterns;
    // The mode whose patterns the page shows, the slot being edited, and the step being edited.
    Mode mode_ = Mode::Arp;
    int slot_ = 0;
    int step_ = 0;
    // The copy of the pattern the step view edits.
    Pattern draft_ = {};
    // Whether the step view is looping the copy on the chord, and whether the
    // chord was playing when the step view opened.
    bool listening_ = false;
    bool resume_ = false;
};
