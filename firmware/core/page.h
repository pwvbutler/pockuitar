// A page of the instrument: what its keys do and what it shows.
// This file has no hardware dependencies.

#pragma once

#include "core/keys.h"
#include "core/screen.h"

class Page {
public:
    // Returns false for a key the page does not use, so that the key keeps the
    // meaning it has on every page.
    virtual bool handle(const KeyPress& press, bool shifted) = 0;
    // The page's name on the mode line of the screen.
    virtual const char* label() const = 0;
    // Fills the screen lines below the mode line.
    virtual void draw(Screen& screen) const = 0;
    // Saves any edit in progress when another page takes over. Returns true if
    // the chord that was playing before the edit should play again.
    virtual bool leave() { return false; }

protected:
    // Pages are never deleted through this class.
    ~Page() = default;
};
