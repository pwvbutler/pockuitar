#include "core/sound_page.h"

#include <cstdio>

#include "core/controller.h"

namespace {

// Keys that play the last chord or a lead note, to hear the settings.
constexpr int HEAR_CHORD = 8;
constexpr int HEAR_NOTE = 9;

// A buffer that holds a line of serial text.
constexpr std::size_t TEXT_SIZE = 112;
// A buffer that holds a value and its unit.
constexpr std::size_t VALUE_SIZE = 16;

// Columns of the screen given to the value, and to the bar beside it.
constexpr int VALUE_COLUMNS = 7;
constexpr int BAR_COLUMNS = SCREEN_COLUMNS - VALUE_COLUMNS;

// The output level at full volume.
constexpr int32_t MAX_OUTPUT_LEVEL = to_q15(0.4f);

// The settings in the order of the number keys that choose them.
enum SettingId { VOLUME, LEAD, WARMTH, BRIGHTNESS, SUSTAIN, PICK_POSITION, STRUM_GAP };

// Numbers are in hundredths of the units shown, and step and coarse are how far
// one press and one shifted press move the value.
struct Setting {
    const char* name;
    const char* unit;
    int low;
    int high;
    int step;
    int coarse;
    int start;
};

constexpr Setting SETTINGS[SoundPage::NUM_SETTINGS] = {
    {"volume", "", 0, 100, 2, 10, 50},
    {"lead", "x", 25, 300, 5, 25, 150},
    {"warmth", "", 0, 10000, 500, 2000, 8000},
    {"brightness", "", 500, 10000, 500, 2000, 3000},
    {"sustain", " s", 50, 1000, 25, 100, 400},
    {"pick position", "%", 500, 5000, 100, 500, 2200},
    {"strum gap", " ms", 100, 4000, 100, 500, 1200},
};

// Returns value / whole of scale, rounded to the nearest number.
int32_t scaled(int value, int32_t scale, int32_t whole) {
    return static_cast<int32_t>((static_cast<int64_t>(value) * scale + whole / 2) / whole);
}

// Writes a value and its unit, without trailing zeros.
void format_value(int setting, int value, char (&out)[VALUE_SIZE]) {
    const int whole = value / 100;
    const int part = value % 100;
    const char* unit = SETTINGS[setting].unit;
    if (part == 0) {
        std::snprintf(out, sizeof(out), "%d%s", whole, unit);
    } else if (part % 10 == 0) {
        std::snprintf(out, sizeof(out), "%d.%d%s", whole, part / 10, unit);
    } else {
        std::snprintf(out, sizeof(out), "%d.%02d%s", whole, part, unit);
    }
}

}  // namespace

SoundPage::SoundPage(Controller& controller) : controller_(controller) {
    for (int i = 0; i < NUM_SETTINGS; ++i) {
        values_[i] = SETTINGS[i].start;
    }
}

void SoundPage::open() {
    show_settings();
}

bool SoundPage::handle(const KeyPress& press, bool shifted) {
    switch (press.action) {
        case Action::Number:
            if (press.number == HEAR_CHORD) {
                controller_.player().play_step(controller_.preview_chord(), full_strum(Roll::Down));
                return true;
            }
            if (press.number == HEAR_NOTE) {
                controller_.player().play_note(controller_.book().note_for_key(1));
                return true;
            }
            cursor_ = press.number - 1;
            break;
        case Action::Up:
        case Action::Down: {
            const Setting& setting = SETTINGS[cursor_];
            const int amount = shifted ? setting.coarse : setting.step;
            int value = values_[cursor_] + (press.action == Action::Up ? amount : -amount);
            value = value < setting.low ? setting.low : (value > setting.high ? setting.high : value);
            if (value == values_[cursor_]) {
                char text[TEXT_SIZE];
                char shown[VALUE_SIZE];
                format_value(cursor_, value, shown);
                std::snprintf(text, sizeof(text), "%s stays at %s", setting.name, shown);
                controller_.show(text);
                return true;
            }
            values_[cursor_] = value;
            apply(cursor_);
            break;
        }
        case Action::Loop:
            values_[cursor_] = SETTINGS[cursor_].start;
            apply(cursor_);
            break;
        case Action::Enter:
            controller_.back_to_play();
            return true;
        default:
            return false;
    }
    show_settings();
    return true;
}

void SoundPage::set_value(int setting, int value) {
    const Setting& limits = SETTINGS[setting];
    values_[setting] = value < limits.low ? limits.low : (value > limits.high ? limits.high : value);
    apply(setting);
}

void SoundPage::apply(int setting) {
    Player& player = controller_.player();
    const int value = values_[setting];
    switch (setting) {
        case VOLUME:
            player.set_output_level(scaled(value * value, MAX_OUTPUT_LEVEL, 100 * 100));
            break;
        case LEAD:
            player.set_lead_level(scaled(value, Q15_ONE, 100));
            break;
        case WARMTH:
            // Full warmth is a damping of a quarter.
            player.set_string(StringSetting::Damping, scaled(value, Q15_ONE / 4, 10000));
            break;
        case BRIGHTNESS:
            player.set_string(StringSetting::Brightness, scaled(value, Q15_ONE, 10000));
            break;
        case SUSTAIN:
            player.set_string(StringSetting::Sustain, value * 10);
            break;
        case PICK_POSITION:
            player.set_string(StringSetting::Position, scaled(value, Q15_ONE, 10000));
            break;
        case STRUM_GAP:
            player.set_strum_gap(scaled(value, player.sample_rate(), 100000));
            break;
        default:
            break;
    }
}

void SoundPage::draw(Screen& screen) const {
    const Setting& setting = SETTINGS[cursor_];
    std::snprintf(screen.line[2], sizeof(screen.line[2]), "%d %s", cursor_ + 1, setting.name);

    char value[VALUE_SIZE];
    format_value(cursor_, values_[cursor_], value);
    // The bar fills from the lowest value to the highest.
    const int filled = scaled(values_[cursor_] - setting.low, BAR_COLUMNS, setting.high - setting.low);
    char bar[BAR_COLUMNS + 1] = {};
    for (int i = 0; i < BAR_COLUMNS; ++i) {
        bar[i] = i < filled ? '#' : '-';
    }
    std::snprintf(screen.line[3], sizeof(screen.line[3]), "%-*.*s%s", VALUE_COLUMNS, VALUE_COLUMNS, value, bar);
}

void SoundPage::show_settings() {
    char text[TEXT_SIZE];
    controller_.show("sound");
    std::snprintf(text, sizeof(text),
                  "1-%d choose  up down change  shift up down more  loop default  %d hear chord  %d hear note  "
                  "enter to play",
                  NUM_SETTINGS, HEAR_CHORD, HEAR_NOTE);
    controller_.show(text);
    for (int i = 0; i < NUM_SETTINGS; ++i) {
        char value[VALUE_SIZE];
        format_value(i, values_[i], value);
        std::snprintf(text, sizeof(text), "%c%d  %-15s%s", i == cursor_ ? '*' : ' ', i + 1, SETTINGS[i].name, value);
        controller_.show(text);
    }
}
