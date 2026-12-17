#include "hw/switches.h"

#include "hardware/gpio.h"

namespace {

// With direct wiring, the pin of each key, in rows from the top of the grid,
// left to right.
constexpr uint KEY_PINS[NUM_KEYS] = {
    0, 7,  12, 17,  // chord page, arp, strum, note
    1, 8,  13, 18,  // 7, 8, 9, up
    2, 9,  14, 19,  // 4, 5, 6, down
    3, 10, 15, 20,  // 1, 2, 3, enter
    6, 11, 16, 21,  // shift, loop, stop, extra
};

// With a matrix, the pins of the rows from the top and the columns from the
// left.
constexpr uint ROW_PINS[KEY_ROWS] = {6, 7, 8, 9, 10};
constexpr uint COLUMN_PINS[KEY_COLUMNS] = {11, 12, 13, 14};
// Time for the columns to settle after the driven row changes.
constexpr uint32_t SETTLE_US = 5;

constexpr int SCAN_MS = 1;
// Room for every key to be pressed and released while the queue is not read.
constexpr int QUEUE_SIZE = 2 * NUM_KEYS;

void init_input(uint pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

// Both readers return a bit for each key whose switch is closed.

// A closed switch pulls its pin low.
uint32_t read_direct() {
    const uint32_t levels = gpio_get_all();
    uint32_t down = 0;
    for (int key = 0; key < NUM_KEYS; ++key) {
        if (!(levels & (1u << KEY_PINS[key]))) {
            down |= 1u << key;
        }
    }
    return down;
}

// A closed switch in the driven row pulls its column low. The other rows are
// left floating.
uint32_t read_matrix() {
    uint32_t down = 0;
    for (int row = 0; row < KEY_ROWS; ++row) {
        gpio_set_dir(ROW_PINS[row], GPIO_OUT);
        busy_wait_us_32(SETTLE_US);
        const uint32_t levels = gpio_get_all();
        gpio_set_dir(ROW_PINS[row], GPIO_IN);
        for (int column = 0; column < KEY_COLUMNS; ++column) {
            if (!(levels & (1u << COLUMN_PINS[column]))) {
                down |= 1u << (row * KEY_COLUMNS + column);
            }
        }
    }
    return down;
}

}  // namespace

void Switches::init(Wiring wiring) {
    wiring_ = wiring;
    if (wiring == Wiring::Direct) {
        for (uint pin : KEY_PINS) {
            init_input(pin);
        }
    } else {
        for (uint pin : COLUMN_PINS) {
            init_input(pin);
        }
        // A row is low whenever it is an output. Pins start with a pull down,
        // which would hold an idle row low enough to disturb the columns.
        for (uint pin : ROW_PINS) {
            gpio_init(pin);
            gpio_disable_pulls(pin);
            gpio_put(pin, false);
        }
    }
    queue_init(&events_, sizeof(KeyEvent), QUEUE_SIZE);
    // A negative period times each scan from the start of the one before.
    add_repeating_timer_ms(-SCAN_MS, on_timer, this, &timer_);
}

bool Switches::next(KeyEvent* event) {
    return queue_try_remove(&events_, event);
}

bool Switches::on_timer(repeating_timer_t* timer) {
    static_cast<Switches*>(timer->user_data)->scan();
    return true;
}

void Switches::scan() {
    const KeyChanges changes = debouncer_.update(wiring_ == Wiring::Direct ? read_direct() : read_matrix());
    for (int key = 0; key < NUM_KEYS; ++key) {
        const uint32_t bit = 1u << key;
        if ((changes.pressed | changes.released) & bit) {
            const KeyEvent event = {static_cast<uint8_t>(key), (changes.pressed & bit) != 0};
            queue_try_add(&events_, &event);
        }
    }
}
