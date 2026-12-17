#include "core/scale_page.h"

#include <cstdio>

#include "core/controller.h"

namespace {

// Edit view number keys.
constexpr int NOTE_LEFT = 4;
constexpr int NOTE_RIGHT = 6;
constexpr int SEMITONE_UP = 8;
constexpr int SEMITONE_DOWN = 2;

// Width of each note column in the serial text.
constexpr int NOTE_COLUMN = 5;
// Width of each note column on the screen, which fits a sharp.
constexpr int SCREEN_NOTE_COLUMN = 2;

// A buffer that holds a line of serial text.
constexpr std::size_t TEXT_SIZE = 96;

// Writes the nine notes in columns for the serial text and returns the length written.
int write_notes(const ChordBook& book, const ScaleNotes& notes, char* out, std::size_t size) {
    int length = 0;
    for (int note : notes) {
        char name[NOTE_NAME_SIZE];
        note_name(book.scale_note(note), name, sizeof(name));
        length += std::snprintf(out + length, size - length, "%*s", NOTE_COLUMN, name);
    }
    return length;
}

// Writes the nine note names without octaves, so that they fit across the screen.
void screen_notes(const ChordBook& book, const ScaleNotes& notes, char (&out)[SCREEN_COLUMNS + 1]) {
    int length = 0;
    for (int note : notes) {
        length += std::snprintf(out + length, sizeof(out) - length, "%-*s", SCREEN_NOTE_COLUMN,
                                pitch_name(book.scale_note(note)));
    }
}

}  // namespace

void ScalePage::open() {
    view_ = View::Scales;
    show_scales();
}

bool ScalePage::leave() {
    if (view_ == View::Edit) {
        controller_.book().store_scale(slot_, draft_);
        view_ = View::Scales;
    }
    return false;
}

bool ScalePage::handle(const KeyPress& press, bool shifted) {
    return view_ == View::Scales ? handle_scales(press, shifted) : handle_edit(press, shifted);
}

bool ScalePage::handle_scales(const KeyPress& press, bool shifted) {
    ChordBook& book = controller_.book();
    switch (press.action) {
        case Action::Number:
            if (shifted) {
                open_edit(press.number - 1);
            } else {
                book.set_scale(press.number - 1);
                show_scales();
            }
            return true;
        case Action::Up:
        case Action::Down: {
            const int direction = press.action == Action::Up ? 1 : -1;
            if (shifted) {
                controller_.step_tempo(direction);
                show_scales();
            } else if (book.change_octave(direction)) {
                show_scales();
            } else {
                controller_.show("no more octaves that way");
            }
            return true;
        }
        case Action::Enter:
            controller_.back_to_play();
            return true;
        default:
            return false;
    }
}

bool ScalePage::handle_edit(const KeyPress& press, bool shifted) {
    switch (press.action) {
        case Action::Stop:
            close_edit(false);
            return true;
        case Action::Enter:
            if (!shifted) {
                return false;
            }
            close_edit(true);
            return true;
        case Action::Number:
            switch (press.number) {
                case NOTE_LEFT:
                    cursor_ = cursor_ > 0 ? cursor_ - 1 : 0;
                    break;
                case NOTE_RIGHT:
                    cursor_ = cursor_ < NUM_NUMBER_KEYS - 1 ? cursor_ + 1 : cursor_;
                    break;
                case SEMITONE_UP:
                case SEMITONE_DOWN: {
                    const int note = draft_[cursor_] + (press.number == SEMITONE_UP ? 1 : -1);
                    if (note < SCALE_NOTE_LOW || note > SCALE_NOTE_HIGH) {
                        controller_.show("notes stay between an octave below and two octaves above the tonic");
                        return true;
                    }
                    draft_[cursor_] = static_cast<int8_t>(note);
                    break;
                }
                default:
                    return false;
            }
            break;
        case Action::Loop:
            draft_ = controller_.book().built_in_scale(slot_);
            break;
        default:
            return false;
    }
    show_edit();
    return true;
}

void ScalePage::open_edit(int slot) {
    slot_ = slot;
    draft_ = controller_.book().scale_notes(slot);
    cursor_ = 0;
    controller_.player().stop_tremolo();
    view_ = View::Edit;
    show_edit();
}

void ScalePage::close_edit(bool save) {
    if (save) {
        controller_.book().store_scale(slot_, draft_);
    }
    view_ = View::Scales;
    controller_.show(save ? "scale saved" : "changes discarded");
    show_scales();
}

void ScalePage::draw(Screen& screen) const {
    const ChordBook& book = controller_.book();
    const char* shift = controller_.shifted() ? " shift" : "";
    if (view_ == View::Scales) {
        const int slot = book.scale();
        std::snprintf(screen.line[1], sizeof(screen.line[1]), "%s  oct %+d%s", label(), book.octave(), shift);
        std::snprintf(screen.line[2], sizeof(screen.line[2]), "%d %s%s", slot + 1, book.scale_name(slot),
                      book.is_scale_edited(slot) ? "*" : "");
        screen_notes(book, book.scale_notes(slot), screen.line[3]);
        return;
    }
    // The edit view takes the whole screen. A star marks notes that differ from the built in ones.
    std::snprintf(screen.line[0], sizeof(screen.line[0]), "%d %s%s", slot_ + 1, book.scale_name(slot_),
                  draft_ != book.built_in_scale(slot_) ? "*" : "");
    screen_notes(book, draft_, screen.line[1]);
    std::snprintf(screen.line[2], sizeof(screen.line[2]), "%*s", SCREEN_NOTE_COLUMN * cursor_ + 1, "^");
    char name[NOTE_NAME_SIZE];
    note_name(book.scale_note(draft_[cursor_]), name, sizeof(name));
    std::snprintf(screen.line[3], sizeof(screen.line[3]), "key %d  %s%s", cursor_ + 1, name, shift);
}

void ScalePage::show_scales() {
    const ChordBook& book = controller_.book();
    char key[KEY_NAME_SIZE];
    book.key_name(key, sizeof(key));
    char text[TEXT_SIZE];
    std::snprintf(text, sizeof(text), "scales  key %s  octave %+d  tempo %.1f  tremolo %s", key, book.octave(),
                  controller_.player().bpm(), controller_.tremolo() ? "on" : "off");
    controller_.show(text);
    controller_.show("1-9 choose  shift 1-9 edit  up down octave  shift up down tempo  note to play");
    for (int slot = 0; slot < NUM_SCALES; ++slot) {
        const int length = std::snprintf(text, sizeof(text), "%c%d  %-19s%-7s", slot == book.scale() ? '*' : ' ',
                                         slot + 1, book.scale_name(slot), book.is_scale_edited(slot) ? "edited" : "");
        write_notes(book, book.scale_notes(slot), text + length, sizeof(text) - length);
        controller_.show(text);
    }
}

void ScalePage::show_edit() {
    const ChordBook& book = controller_.book();
    char text[TEXT_SIZE];
    std::snprintf(text, sizeof(text), "edit scale %d %s%s", slot_ + 1, book.scale_name(slot_),
                  draft_ != book.built_in_scale(slot_) ? "  edited" : "");
    controller_.show(text);
    controller_.show("4 6 move  8 2 semitone up down  loop built in notes  shift enter save  stop discard");
    int length = 0;
    for (int number = 1; number <= NUM_NUMBER_KEYS; ++number) {
        length += std::snprintf(text + length, sizeof(text) - length, "%*d", NOTE_COLUMN, number);
    }
    controller_.show(text);
    write_notes(book, draft_, text, sizeof(text));
    controller_.show(text);
    std::snprintf(text, sizeof(text), "%*s", NOTE_COLUMN * cursor_ + NOTE_COLUMN, "^");
    controller_.show(text);
}
