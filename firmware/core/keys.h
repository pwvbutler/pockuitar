// Turns key switches, and characters read over serial, into actions.
//
// The rest of the program only sees actions, so the source of a key press does
// not matter to it. This file has no hardware dependencies.

#pragma once

enum class Action {
    None,
    Number,
    ChordPage,
    Arp,
    Strum,
    Note,
    Shift,
    Loop,
    Up,
    Down,
    Enter,
    Stop,
};

struct KeyPress {
    Action action = Action::None;
    // 1 to 9 when the action is Number.
    int number = 0;
};

// The switches form a grid and are numbered from the top left, along each row.
constexpr int KEY_ROWS = 5;
constexpr int KEY_COLUMNS = 4;
constexpr int NUM_KEYS = KEY_ROWS * KEY_COLUMNS;

// Returns the action for a switch, or Action::None if it has none.
KeyPress action_for_key(int key);

// Laptop uses letter keys. Numpad uses the characters a numpad sends with Num
// Lock on.
enum class Layout { Laptop, Numpad };

// Returns the action for a character, or Action::None if the layout does not use it.
KeyPress action_for(Layout layout, int c);
