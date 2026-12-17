// Driver for a 128 by 32 SSD1306 OLED on I2C.
//
// Text and pixels are drawn into a framebuffer in RAM, and flush sends the
// whole buffer to the display. The screen holds 4 lines of 21 characters, or
// 2 lines of 18 tall bold characters.

#pragma once

#include <cstdint>

#include "hardware/i2c.h"

constexpr int OLED_WIDTH = 128;
constexpr int OLED_HEIGHT = 32;
constexpr int OLED_LINES = OLED_HEIGHT / 8;
constexpr int OLED_COLUMNS = OLED_WIDTH / 6;

// Bold text is 4 lines of 18 characters.
constexpr int OLED_BOLD_COLUMNS = 18;

// Double size text is 2 lines of 10 characters.
constexpr int OLED_BIG_LINES = 2;
constexpr int OLED_BIG_COLUMNS = 10;

// Tall bold text is 2 lines of 18 characters, each 16 pixels high.
constexpr int OLED_TALL_LINES = 2;
constexpr int OLED_TALL_COLUMNS = OLED_BOLD_COLUMNS;

// Marks that take the place of one tall character.
enum class Symbol : uint8_t { Play, Record, Stop, Shift, Note };

class Oled {
public:
    // Returns the first address an OLED answers at, 0x3C or 0x3D, or 0 if none does.
    static uint8_t find(i2c_inst_t* i2c);

    // Sets up the display and returns false if nothing answers at the address.
    bool init(i2c_inst_t* i2c, uint8_t address);

    void clear();

    // Draws text starting at a line, 0 to 3, and a column, 0 to 20. Text that
    // runs past the right edge is cut off.
    void text(int line, int column, const char* string);

    // Draws bold text at the normal height, with a line of 0 to 3 and a column
    // of 0 to 17. Each letter is thickened by one pixel to the right.
    void bold_text(int line, int column, const char* string);

    // Draws text at double size, with a line of 0 or 1 and a column of 0 to 9.
    void big_text(int line, int column, const char* string);

    // Draws bold text at double height, with a line of 0 or 1 and a column of
    // 0 to 17. The text sits one pixel in from the left, which leaves a margin
    // on both sides of an inverted cell.
    void tall_text(int line, int column, const char* string);

    // Draws a symbol in one cell of the tall text.
    void symbol(int line, int column, Symbol symbol);

    // Swaps lit and unlit pixels behind a run of tall text cells. Runs that
    // touch share a column of pixels, so invert neighbouring cells in one run.
    void invert(int line, int column, int count);

    // Lights or clears one pixel. Pixels off the screen are ignored.
    void pixel(int x, int y, bool on);

    // Sends the framebuffer to the display.
    bool flush();

private:
    bool command(uint8_t byte);
    void set_pixel(int x, int y);
    void tall_cell(int line, int column, const uint8_t* columns);

    i2c_inst_t* i2c_ = nullptr;
    uint8_t address_ = 0;
    uint8_t buffer_[OLED_WIDTH * OLED_LINES] = {};
};
