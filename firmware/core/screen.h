// The text a 128x32 display shows. This file has no hardware dependencies.

#pragma once

constexpr int SCREEN_ROWS = 4;
constexpr int SCREEN_COLUMNS = 21;

struct Screen {
    char line[SCREEN_ROWS][SCREEN_COLUMNS + 1] = {};
};
