#include "oled.h"

#include <cstring>

#include "font5x7.h"

namespace {

// Control byte values that say whether the next byte is a command or pixel data.
constexpr uint8_t CONTROL_COMMAND = 0x00;
constexpr uint8_t CONTROL_DATA = 0x40;

constexpr int CHAR_ADVANCE = FONT_WIDTH + 1;
constexpr int BOLD_ADVANCE = FONT_WIDTH + 2;
constexpr int FONT_HEIGHT = 7;
constexpr int BIG_SCALE = 2;
constexpr int BIG_ADVANCE = CHAR_ADVANCE * BIG_SCALE;
constexpr int BIG_LINE_HEIGHT = OLED_HEIGHT / OLED_BIG_LINES;

// A tall cell is a bold glyph and one blank column, and spans two display pages.
constexpr int TALL_ADVANCE = BOLD_ADVANCE;
constexpr int TALL_GLYPH_WIDTH = FONT_WIDTH + 1;
constexpr int TALL_PAGES = OLED_LINES / OLED_TALL_LINES;
constexpr int TALL_MARGIN = 1;
constexpr int TALL_LINE_HEIGHT = OLED_HEIGHT / OLED_TALL_LINES;

// Pixel rows each row of the font takes, from the top. Most are doubled, and the
// single rows make the letters a little shorter than twice the font's height.
constexpr uint8_t TALL_ROW_HEIGHTS[FONT_HEIGHT] = {2, 1, 2, 2, 2, 1, 2};

constexpr int tall_glyph_height() {
    int height = 0;
    for (uint8_t rows : TALL_ROW_HEIGHTS) {
        height += rows;
    }
    return height;
}

// An inverted box leaves a pixel row clear above and below, so the boxes of two
// lines have a gap between them. The letters sit in the middle of the box.
constexpr int TALL_BOX_TOP = 1;
constexpr int TALL_BOX_HEIGHT = TALL_LINE_HEIGHT - 2 * TALL_BOX_TOP;
constexpr int TALL_GLYPH_TOP = TALL_BOX_TOP + (TALL_BOX_HEIGHT - tall_glyph_height()) / 2;

// Symbols in the order of Symbol, laid out like the font but six columns wide.
constexpr uint8_t SYMBOLS[][TALL_GLYPH_WIDTH] = {
    {0x7F, 0x3E, 0x3E, 0x1C, 0x1C, 0x08},  // play
    {0x1C, 0x3E, 0x3E, 0x3E, 0x3E, 0x1C},  // record
    {0x3E, 0x3E, 0x3E, 0x3E, 0x3E, 0x3E},  // stop
    {0x08, 0x0C, 0x7E, 0x7E, 0x0C, 0x08},  // shift
    {0x30, 0x70, 0x7F, 0x3F, 0x02, 0x0C},  // note
};

constexpr uint8_t OLED_ADDRESSES[] = {0x3C, 0x3D};

}  // namespace

uint8_t Oled::find(i2c_inst_t* i2c) {
    for (uint8_t address : OLED_ADDRESSES) {
        uint8_t byte;
        if (i2c_read_blocking(i2c, address, &byte, 1, false) >= 0) {
            return address;
        }
    }
    return 0;
}

bool Oled::command(uint8_t byte) {
    uint8_t message[2] = {CONTROL_COMMAND, byte};
    return i2c_write_blocking(i2c_, address_, message, 2, false) == 2;
}

bool Oled::init(i2c_inst_t* i2c, uint8_t address) {
    i2c_ = i2c;
    address_ = address;

    const uint8_t setup[] = {
        0xAE,        // display off
        0xD5, 0x80,  // clock divide and oscillator frequency
        0xA8, 0x1F,  // multiplex ratio for 32 rows
        0xD3, 0x00,  // no display offset
        0x40,        // start line 0
        0x8D, 0x14,  // enable the charge pump
        0x20, 0x00,  // horizontal addressing mode
        0xA0,        // column order for a header on the right
        0xC0,        // row order for a header on the right
        0xDA, 0x02,  // sequential pin layout for 32 rows
        0x81, 0x8F,  // contrast
        0xD9, 0xF1,  // pre-charge period
        0xDB, 0x40,  // VCOM deselect level
        0xA4,        // show the framebuffer
        0xA6,        // normal, not inverted
        0xAF,        // display on
    };
    for (uint8_t byte : setup) {
        if (!command(byte)) {
            return false;
        }
    }
    clear();
    return flush();
}

void Oled::clear() {
    std::memset(buffer_, 0, sizeof(buffer_));
}

void Oled::text(int line, int column, const char* string) {
    if (line < 0 || line >= OLED_LINES) {
        return;
    }
    for (; *string != '\0' && column < OLED_COLUMNS; ++string, ++column) {
        if (column < 0) {
            continue;
        }
        int c = static_cast<unsigned char>(*string);
        if (c < FONT_FIRST || c > FONT_LAST) {
            c = '?';
        }
        uint8_t* cell = &buffer_[line * OLED_WIDTH + column * CHAR_ADVANCE];
        std::memcpy(cell, FONT5X7[c - FONT_FIRST], FONT_WIDTH);
        cell[FONT_WIDTH] = 0;
    }
}

void Oled::bold_text(int line, int column, const char* string) {
    if (line < 0 || line >= OLED_LINES) {
        return;
    }
    for (; *string != '\0' && column < OLED_BOLD_COLUMNS; ++string, ++column) {
        if (column < 0) {
            continue;
        }
        int c = static_cast<unsigned char>(*string);
        if (c < FONT_FIRST || c > FONT_LAST) {
            c = '?';
        }
        const uint8_t* glyph = FONT5X7[c - FONT_FIRST];
        uint8_t* cell = &buffer_[line * OLED_WIDTH + column * BOLD_ADVANCE];
        // Each column also takes the pixels of the column before it, which
        // makes every vertical stroke two pixels wide.
        for (int x = 0; x <= FONT_WIDTH; ++x) {
            const uint8_t here = x < FONT_WIDTH ? glyph[x] : 0;
            const uint8_t before = x > 0 ? glyph[x - 1] : 0;
            cell[x] = here | before;
        }
        cell[FONT_WIDTH + 1] = 0;
    }
}

void Oled::set_pixel(int x, int y) {
    buffer_[(y / 8) * OLED_WIDTH + x] |= static_cast<uint8_t>(1 << (y % 8));
}

void Oled::big_text(int line, int column, const char* string) {
    if (line < 0 || line >= OLED_BIG_LINES) {
        return;
    }
    // Centre the glyph rows in the line.
    const int top = line * BIG_LINE_HEIGHT + (BIG_LINE_HEIGHT - FONT_HEIGHT * BIG_SCALE) / 2;
    for (; *string != '\0' && column < OLED_BIG_COLUMNS; ++string, ++column) {
        if (column < 0) {
            continue;
        }
        int c = static_cast<unsigned char>(*string);
        if (c < FONT_FIRST || c > FONT_LAST) {
            c = '?';
        }
        const int left = column * BIG_ADVANCE;
        for (int x = 0; x < FONT_WIDTH; ++x) {
            const uint8_t bits = FONT5X7[c - FONT_FIRST][x];
            for (int y = 0; y < FONT_HEIGHT; ++y) {
                if (!(bits & (1 << y))) {
                    continue;
                }
                for (int dx = 0; dx < BIG_SCALE; ++dx) {
                    for (int dy = 0; dy < BIG_SCALE; ++dy) {
                        set_pixel(left + x * BIG_SCALE + dx, top + y * BIG_SCALE + dy);
                    }
                }
            }
        }
    }
}

void Oled::tall_cell(int line, int column, const uint8_t* columns) {
    const int left = TALL_MARGIN + column * TALL_ADVANCE;
    for (int x = 0; x < TALL_ADVANCE; ++x) {
        const uint8_t bits = x < TALL_GLYPH_WIDTH ? columns[x] : 0;
        // Each font row becomes one or two pixel rows.
        uint16_t tall = 0;
        int top = TALL_GLYPH_TOP;
        for (int y = 0; y < FONT_HEIGHT; ++y) {
            if (bits & (1 << y)) {
                tall |= static_cast<uint16_t>(((1 << TALL_ROW_HEIGHTS[y]) - 1) << top);
            }
            top += TALL_ROW_HEIGHTS[y];
        }
        for (int page = 0; page < TALL_PAGES; ++page) {
            buffer_[(line * TALL_PAGES + page) * OLED_WIDTH + left + x] = static_cast<uint8_t>(tall >> (8 * page));
        }
    }
}

void Oled::tall_text(int line, int column, const char* string) {
    if (line < 0 || line >= OLED_TALL_LINES) {
        return;
    }
    for (; *string != '\0' && column < OLED_TALL_COLUMNS; ++string, ++column) {
        if (column < 0) {
            continue;
        }
        int c = static_cast<unsigned char>(*string);
        if (c < FONT_FIRST || c > FONT_LAST) {
            c = '?';
        }
        const uint8_t* glyph = FONT5X7[c - FONT_FIRST];
        uint8_t bold[TALL_GLYPH_WIDTH];
        for (int x = 0; x < TALL_GLYPH_WIDTH; ++x) {
            const uint8_t here = x < FONT_WIDTH ? glyph[x] : 0;
            const uint8_t before = x > 0 ? glyph[x - 1] : 0;
            bold[x] = here | before;
        }
        tall_cell(line, column, bold);
    }
}

void Oled::symbol(int line, int column, Symbol symbol) {
    if (line < 0 || line >= OLED_TALL_LINES || column < 0 || column >= OLED_TALL_COLUMNS) {
        return;
    }
    tall_cell(line, column, SYMBOLS[static_cast<int>(symbol)]);
}

void Oled::invert(int line, int column, int count) {
    if (line < 0 || line >= OLED_TALL_LINES || column < 0 || count <= 0 || column + count > OLED_TALL_COLUMNS) {
        return;
    }
    // The run takes the margin column after its last cell too.
    const int first = column * TALL_ADVANCE;
    const int last = (column + count) * TALL_ADVANCE;
    const uint16_t box = static_cast<uint16_t>(((1 << TALL_BOX_HEIGHT) - 1) << TALL_BOX_TOP);
    for (int page = 0; page < TALL_PAGES; ++page) {
        const uint8_t mask = static_cast<uint8_t>(box >> (8 * page));
        for (int x = first; x <= last; ++x) {
            buffer_[(line * TALL_PAGES + page) * OLED_WIDTH + x] ^= mask;
        }
    }
}

void Oled::pixel(int x, int y, bool on) {
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) {
        return;
    }
    uint8_t& page = buffer_[(y / 8) * OLED_WIDTH + x];
    const uint8_t bit = static_cast<uint8_t>(1 << (y % 8));
    page = on ? (page | bit) : (page & ~bit);
}

bool Oled::flush() {
    // Cover the whole screen, then send every byte in one transfer.
    const uint8_t window[] = {0x21, 0, OLED_WIDTH - 1, 0x22, 0, OLED_LINES - 1};
    for (uint8_t byte : window) {
        if (!command(byte)) {
            return false;
        }
    }
    uint8_t message[1 + sizeof(buffer_)];
    message[0] = CONTROL_DATA;
    std::memcpy(message + 1, buffer_, sizeof(buffer_));
    return i2c_write_blocking(i2c_, address_, message, sizeof(message), false) ==
           static_cast<int>(sizeof(message));
}
