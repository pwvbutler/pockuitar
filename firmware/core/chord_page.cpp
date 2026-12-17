#include "core/chord_page.h"

#include <cstdio>

#include "core/controller.h"

namespace {

// Edit view number keys.
constexpr int STRING_LEFT = 4;
constexpr int STRING_RIGHT = 6;
constexpr int FRET_UP = 8;
constexpr int FRET_DOWN = 2;
constexpr int STRUM_KEY = 5;

}  // namespace

void ChordPage::open() {
    view_ = View::Pick;
    controller_.player().stop();
    show_chords();
}

bool ChordPage::handle(const KeyPress& press, bool shifted) {
    return view_ == View::Pick ? handle_pick(press, shifted) : handle_edit(press, shifted);
}

bool ChordPage::handle_pick(const KeyPress& press, bool shifted) {
    ChordBook& book = controller_.book();
    switch (press.action) {
        case Action::ChordPage:
            book.next_preset();
            break;
        case Action::Number:
            if (shifted) {
                book.set_root(press.number);
                break;
            }
            number_ = press.number;
            degree_ = book.degree_for_key(press.number);
            view_ = View::Edit;
            strum();
            show_edit();
            return true;
        case Action::Up:
            book.change_key(1);
            break;
        case Action::Down:
            book.change_key(-1);
            break;
        case Action::Enter:
            controller_.set_mode(controller_.player().mode());
            return true;
        default:
            return false;
    }
    show_chords();
    return true;
}

bool ChordPage::handle_edit(const KeyPress& press, bool shifted) {
    ChordBook& book = controller_.book();
    switch (press.action) {
        case Action::Number:
            switch (press.number) {
                case STRING_LEFT:
                    string_ = string_ > 0 ? string_ - 1 : 0;
                    break;
                case STRING_RIGHT:
                    string_ = string_ < NUM_STRINGS - 1 ? string_ + 1 : string_;
                    break;
                case FRET_UP:
                case FRET_DOWN:
                    if (book.move_fret(degree_, string_, press.number == FRET_UP ? 1 : -1)) {
                        pluck_string();
                    }
                    break;
                case STRUM_KEY:
                    strum();
                    break;
                default:
                    return false;
            }
            break;
        case Action::Up:
        case Action::Down:
            if (book.move_shape(degree_, press.action == Action::Up ? 1 : -1)) {
                strum();
            }
            break;
        case Action::Loop:
            if (shifted) {
                book.reset(degree_);
            } else if (!book.toggle_mute(degree_, string_)) {
                controller_.show("a chord needs at least one string");
            }
            strum();
            break;
        case Action::Enter:
            view_ = View::Pick;
            show_chords();
            return true;
        default:
            return false;
    }
    show_edit();
    return true;
}

void ChordPage::draw(Screen& screen) const {
    const ChordBook& book = controller_.book();
    if (view_ == View::Pick) {
        std::snprintf(screen.line[2], sizeof(screen.line[2]), "preset %s", book.preset_name());
        return;
    }
    // The edit view takes the whole screen.
    char name[CHORD_NAME_SIZE];
    book.chord_name(degree_, name, sizeof(name));
    std::snprintf(screen.line[0], sizeof(screen.line[0]), "%d %s%s%s", number_, name,
                  book.is_edited(degree_) ? " edited" : "", controller_.shifted() ? " shift" : "");
    // Each string takes three columns, as the frets do.
    std::snprintf(screen.line[1], sizeof(screen.line[1]), "  E  A  D  G  B  e");
    char frets[FRETS_SIZE];
    format_frets(book.shape(degree_), frets);
    std::snprintf(screen.line[2], sizeof(screen.line[2]), "%s", frets);
    std::snprintf(screen.line[3], sizeof(screen.line[3]), "%*s", 3 * string_ + 3, "^");
}

void ChordPage::strum() {
    controller_.player().play_step(controller_.book().shape(degree_), full_strum(Roll::Down));
}

void ChordPage::pluck_string() {
    const int midi = string_note(controller_.book().shape(degree_), string_);
    if (midi != NO_NOTE) {
        controller_.player().pluck(string_, midi);
    }
}

void ChordPage::show_chords() {
    const ChordBook& book = controller_.book();
    char key[KEY_NAME_SIZE];
    book.key_name(key, sizeof(key));
    char text[192];
    int length = std::snprintf(text, sizeof(text), "chord page  key %s  preset %s\n", key, book.preset_name());
    for (int number = 1; number <= NUM_NUMBER_KEYS; ++number) {
        char name[CHORD_NAME_SIZE];
        book.chord_name(book.degree_for_key(number), name, sizeof(name));
        length += std::snprintf(text + length, sizeof(text) - length, "%s%d %s", number == 1 ? "" : "  ", number, name);
    }
    controller_.show(text);
}

void ChordPage::show_edit() {
    Screen screen;
    draw(screen);
    char text[SCREEN_ROWS * (SCREEN_COLUMNS + 1)];
    std::snprintf(text, sizeof(text), "%s\n%s\n%s\n%s", screen.line[0], screen.line[1], screen.line[2],
                  screen.line[3]);
    controller_.show(text);
}
