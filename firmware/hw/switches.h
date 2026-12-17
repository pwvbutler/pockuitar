// Reads the key switches. A timer samples and debounces them every millisecond,
// so presses are not lost while the program is busy, and queues each change to
// be collected.
//
// The switches can be wired in one of two ways. With direct wiring each switch
// is between its own GPIO pin and ground. With a matrix each switch joins a row
// pin to a column pin, through a diode that lets current flow only from the
// column to the row, so that any number of held keys reads correctly. The rows
// are driven low one at a time and the columns read.

#pragma once

#include "pico/time.h"
#include "pico/util/queue.h"

#include "core/debounce.h"

enum class Wiring { Direct, Matrix };

// A key going down or coming up. Keys are numbered as for action_for_key.
struct KeyEvent {
    uint8_t key;
    bool down;
};

class Switches {
public:
    // Sets up the pins and starts the timer. The object must not move or be
    // destroyed afterwards.
    void init(Wiring wiring);

    // Takes the oldest change not yet collected. Returns false if there is none.
    bool next(KeyEvent* event);

private:
    static bool on_timer(repeating_timer_t* timer);
    void scan();

    Wiring wiring_ = Wiring::Direct;
    repeating_timer_t timer_ = {};
    queue_t events_ = {};
    Debouncer debouncer_;
};
