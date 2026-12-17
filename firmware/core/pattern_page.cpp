#include "core/pattern_page.h"

#include <cstdio>

#include "core/controller.h"

namespace {

// Step view keys. The step keys move only when shifted, since 4 and 6 are also strings.
constexpr int PREVIOUS_STEP = 4;
constexpr int NEXT_STEP = 6;
constexpr int LISTEN_KEY = 8;
constexpr int COPY_KEY = 9;

// Width of the label in front of each pattern grid row, and of each step column.
constexpr int GRID_LABEL = 5;
constexpr int GRID_COLUMN = 3;

// String names ordered like a chord shape.
constexpr const char* STRING_NAMES[NUM_STRINGS] = {"E", "A", "D", "G", "B", "e"};

// A buffer that holds a line of serial text.
constexpr std::size_t TEXT_SIZE = 256;
// A buffer that holds the chord keys using a slot.
constexpr std::size_t USERS_SIZE = NUM_PATTERN_KEYS * 2 + 1;

const char* mode_name(Mode mode) {
    return mode == Mode::Strum ? "strum" : "arp";
}

bool plucks_every_string(const Step& step) {
    for (Articulation articulation : step.strings) {
        if (articulation != Articulation::Pluck) {
            return false;
        }
    }
    return true;
}

// The mark for one string of one step: a dot if it is left alone, h or p for a
// hammer on or pull off, and for a pluck the strum direction, or o if played together.
char grid_mark(const Step& step, int number) {
    switch (step.strings[string_index(number)]) {
        case Articulation::Hammer:
            return 'h';
        case Articulation::Pull:
            return 'p';
        case Articulation::Pluck:
            return step.roll == Roll::Down ? 'D' : (step.roll == Roll::Up ? 'U' : 'o');
        default:
            return '.';
    }
}

// A strum is shown by its direction, in lower case if it does not pluck every string.
char strum_mark(const Step& step) {
    const bool full = plucks_every_string(step);
    if (step.roll == Roll::Down) {
        return full ? 'D' : 'd';
    }
    return full ? 'U' : 'u';
}

// Writes a pattern on one line for the serial text. A step played together is
// shown as its string numbers, low strings first.
void write_summary(const Pattern& pattern, Mode mode, char* out, std::size_t size) {
    std::size_t length = 0;
    auto add = [&](char c) {
        if (length + 1 < size) {
            out[length++] = c;
        }
    };
    for (int i = 0; i < pattern.length; ++i) {
        const Step& step = pattern.steps[i];
        if (mode != Mode::Strum && i > 0) {
            add(' ');
        }
        if (is_rest(step)) {
            add('.');
        } else if (step.roll != Roll::Together) {
            add(strum_mark(step));
        } else {
            for (int number = NUM_STRINGS; number > 0; --number) {
                const Articulation articulation = step.strings[string_index(number)];
                if (articulation == Articulation::None) {
                    continue;
                }
                add(static_cast<char>('0' + number));
                if (articulation != Articulation::Pluck) {
                    add(grid_mark(step, number));
                }
            }
        }
    }
    out[length] = '\0';
}

// Writes a pattern with one character per step, so that it fits across the
// screen. A step played together is shown as its string number, or + for more
// than one string.
void screen_summary(const Pattern& pattern, char (&out)[MAX_STEPS + 1]) {
    for (int i = 0; i < pattern.length; ++i) {
        const Step& step = pattern.steps[i];
        char mark = '.';
        if (!is_rest(step)) {
            if (step.roll != Roll::Together) {
                mark = strum_mark(step);
            } else {
                for (int number = 1; number <= NUM_STRINGS; ++number) {
                    if (step.strings[string_index(number)] != Articulation::None) {
                        mark = mark == '.' ? static_cast<char>('0' + number) : '+';
                    }
                }
            }
        }
        out[i] = mark;
    }
    out[pattern.length] = '\0';
}

// Writes the chord keys that point at a slot, or "none".
void write_users(const PatternBook& book, int slot, char (&out)[USERS_SIZE]) {
    int length = 0;
    for (int number = 1; number <= NUM_PATTERN_KEYS; ++number) {
        if (book.slot_for_key(number) == slot) {
            length += std::snprintf(out + length, sizeof(out) - length, "%s%d", length == 0 ? "" : " ", number);
        }
    }
    if (length == 0) {
        std::snprintf(out, sizeof(out), "none");
    }
}

// Returns the strings of the nearest step before this one that plays any, or a
// pluck on every string.
Step earlier_strum(const Pattern& pattern, int step) {
    for (int i = step - 1; i >= 0; --i) {
        if (!is_rest(pattern.steps[i])) {
            return pattern.steps[i];
        }
    }
    return full_strum(Roll::Down);
}

}  // namespace

void PatternPage::open(Mode mode) {
    mode_ = mode;
    view_ = View::Patterns;
    show_patterns();
}

bool PatternPage::leave() {
    if (view_ == View::Patterns) {
        return false;
    }
    book().set_pattern(slot_, draft_);
    view_ = View::Patterns;
    return resume_ || listening_;
}

const char* PatternPage::label() const {
    return mode_ == Mode::Strum ? "strum patterns" : "arp patterns";
}

PatternBook& PatternPage::book() const {
    return controller_.patterns(mode_);
}

bool PatternPage::handle(const KeyPress& press, bool shifted) {
    switch (view_) {
        case View::Patterns:
            return handle_patterns(press, shifted);
        case View::Steps:
            return handle_steps(press, shifted);
        default:
            return handle_copy(press);
    }
}

bool PatternPage::handle_patterns(const KeyPress& press, bool shifted) {
    switch (press.action) {
        case Action::Number:
            if (!shifted) {
                open_steps(press.number - 1);
                return true;
            }
            book().assign(controller_.last_key(), press.number - 1);
            // Keep a playing chord on its key's patterns, which may now be different ones.
            if (controller_.player().playing()) {
                controller_.play_last();
            }
            break;
        case Action::Up:
        case Action::Down:
            controller_.step_tempo(press.action == Action::Up ? 1 : -1, shifted);
            break;
        case Action::Enter:
            controller_.back_to_play();
            return true;
        default:
            return false;
    }
    show_patterns();
    return true;
}

void PatternPage::open_steps(int slot) {
    slot_ = slot;
    draft_ = book().pattern(slot);
    step_ = 0;
    listening_ = false;
    resume_ = controller_.player().playing();
    controller_.player().stop();
    view_ = View::Steps;
    show_steps();
}

bool PatternPage::handle_steps(const KeyPress& press, bool shifted) {
    const bool number = press.action == Action::Number;
    if (press.action == Action::Stop) {
        close_steps(false);
        return true;
    }
    if (press.action == Action::Enter && shifted) {
        close_steps(true);
        return true;
    }
    if (number && press.number == COPY_KEY) {
        view_ = View::Copy;
        show_copy();
        return true;
    }

    if (press.action == Action::Enter) {
        if (step_ == draft_.length - 1) {
            if (draft_.length == MAX_STEPS) {
                char text[40];
                std::snprintf(text, sizeof(text), "a pattern has at most %d steps", MAX_STEPS);
                controller_.show(text);
                return true;
            }
            draft_.steps[draft_.length++] = {};
        }
        ++step_;
        preview_step();
    } else if (number && shifted && (press.number == PREVIOUS_STEP || press.number == NEXT_STEP)) {
        const int steps = press.number == NEXT_STEP ? 1 : -1;
        step_ = (step_ + steps + draft_.length) % draft_.length;
        preview_step();
    } else if (press.action == Action::Loop && shifted) {
        if (draft_.length == 1) {
            controller_.show("a pattern needs at least one step");
            return true;
        }
        delete_step();
    } else if (press.action == Action::Loop) {
        draft_.steps[step_] = {};
    } else if (number && press.number == LISTEN_KEY) {
        listening_ = !listening_;
        if (!listening_) {
            controller_.player().stop();
        }
    } else if (mode_ == Mode::Strum && (press.action == Action::Up || press.action == Action::Down)) {
        set_direction(press.action == Action::Up ? Roll::Up : Roll::Down);
        preview_step();
    } else if (mode_ == Mode::Strum && number && press.number <= NUM_STRINGS) {
        if (!toggle_strum_string(press.number)) {
            return true;
        }
        preview_step();
    } else if (mode_ == Mode::Arp && number && press.number <= NUM_STRINGS) {
        cycle_arp_string(press.number);
    } else {
        return false;
    }
    if (listening_) {
        play_draft();
    }
    show_steps();
    return true;
}

// Moves one string of the current step to its next articulation.
void PatternPage::cycle_arp_string(int number) {
    Articulation& articulation = draft_.steps[step_].strings[string_index(number)];
    constexpr int CHOICES = static_cast<int>(Articulation::Pull) + 1;
    articulation = static_cast<Articulation>((static_cast<int>(articulation) + 1) % CHOICES);
    if (articulation != Articulation::None && !listening_) {
        Step alone;
        alone.strings[string_index(number)] = articulation;
        controller_.player().play_step(controller_.preview_chord(), alone);
    }
}

// Adds or removes one string from the current strum. Returns false if it cannot.
bool PatternPage::toggle_strum_string(int number) {
    Step step = draft_.steps[step_];
    if (is_rest(step)) {
        controller_.show("set up or down before choosing strings");
        return false;
    }
    Articulation& articulation = step.strings[string_index(number)];
    articulation = articulation == Articulation::None ? Articulation::Pluck : Articulation::None;
    if (is_rest(step)) {
        controller_.show("a strum needs at least one string");
        return false;
    }
    draft_.steps[step_] = step;
    return true;
}

void PatternPage::set_direction(Roll roll) {
    Step& step = draft_.steps[step_];
    if (is_rest(step)) {
        step = earlier_strum(draft_, step_);
    }
    step.roll = roll;
}

void PatternPage::delete_step() {
    for (int i = step_; i < draft_.length - 1; ++i) {
        draft_.steps[i] = draft_.steps[i + 1];
    }
    --draft_.length;
    step_ = step_ < draft_.length ? step_ : draft_.length - 1;
}

// Plays the current step once, unless the copy is looping already.
void PatternPage::preview_step() {
    const Step& step = draft_.steps[step_];
    if (!listening_ && !is_rest(step)) {
        controller_.player().play_step(controller_.preview_chord(), step);
    }
}

// Loops the copy on the chord in place of the saved pattern for this mode.
void PatternPage::play_draft() {
    const int key = controller_.last_key();
    const Pattern& arp = mode_ == Mode::Arp ? draft_ : controller_.patterns(Mode::Arp).pattern_for_key(key);
    const Pattern& strum = mode_ == Mode::Strum ? draft_ : controller_.patterns(Mode::Strum).pattern_for_key(key);
    controller_.player().set_mode(mode_);
    controller_.player().play(controller_.preview_chord(), arp, strum);
}

void PatternPage::close_steps(bool save) {
    if (save) {
        book().set_pattern(slot_, draft_);
    }
    view_ = View::Patterns;
    // Play the chord on its own patterns again if it was playing before or the copy was looping.
    if (resume_ || listening_) {
        controller_.play_last();
    }
    listening_ = false;
    controller_.show(save ? "pattern saved" : "changes discarded");
    show_patterns();
}

bool PatternPage::handle_copy(const KeyPress& press) {
    switch (press.action) {
        case Action::Stop:
            close_steps(false);
            return true;
        case Action::Number:
            book().assign(press.number, slot_);
            break;
        case Action::Loop:
            for (int number = 1; number <= NUM_PATTERN_KEYS; ++number) {
                book().assign(number, slot_);
            }
            break;
        case Action::Enter:
            view_ = View::Steps;
            show_steps();
            return true;
        default:
            return false;
    }
    show_copy();
    return true;
}

void PatternPage::draw(Screen& screen) const {
    const PatternBook& patterns = book();
    char summary[MAX_STEPS + 1];
    if (view_ == View::Patterns) {
        const int key = controller_.last_key();
        const int slot = patterns.slot_for_key(key);
        char name[CHORD_NAME_SIZE];
        const ChordBook& chords = controller_.book();
        chords.chord_name(chords.degree_for_key(key), name, sizeof(name));
        std::snprintf(screen.line[2], sizeof(screen.line[2]), "%d %s  slot %d", key, name, slot + 1);
        screen_summary(patterns.pattern(slot), summary);
        std::snprintf(screen.line[3], sizeof(screen.line[3]), "%s", summary);
        return;
    }
    if (view_ == View::Copy) {
        char users[USERS_SIZE];
        write_users(patterns, slot_, users);
        std::snprintf(screen.line[1], sizeof(screen.line[1]), "%s slot %d%s", mode_name(mode_), slot_ + 1,
                      controller_.shifted() ? " shift" : "");
        std::snprintf(screen.line[2], sizeof(screen.line[2]), "used by chords");
        std::snprintf(screen.line[3], sizeof(screen.line[3]), "%s", users);
        return;
    }
    // The step view takes the whole screen: the pattern with a cursor under the
    // current step, and that step's strings from 6 to 1.
    std::snprintf(screen.line[0], sizeof(screen.line[0]), "%s %d  %d/%d%s", mode_name(mode_), slot_ + 1, step_ + 1,
                  draft_.length, controller_.shifted() ? " shift" : "");
    screen_summary(draft_, summary);
    // A looping copy is marked to the right of the longest pattern.
    std::snprintf(screen.line[1], sizeof(screen.line[1]), "%-*s%s", SCREEN_COLUMNS - 4, summary,
                  listening_ ? "loop" : "");
    std::snprintf(screen.line[2], sizeof(screen.line[2]), "%*s", step_ + 1, "^");
    int length = 0;
    for (int number = NUM_STRINGS; number > 0; --number) {
        length += std::snprintf(screen.line[3] + length, sizeof(screen.line[3]) - length, "%d%c ", number,
                                grid_mark(draft_.steps[step_], number));
    }
}

void PatternPage::show_patterns() {
    const PatternBook& patterns = book();
    const ChordBook& chords = controller_.book();
    const int key = controller_.last_key();
    const int current = patterns.slot_for_key(key);
    char name[CHORD_NAME_SIZE];
    chords.chord_name(chords.degree_for_key(key), name, sizeof(name));

    char text[TEXT_SIZE];
    std::snprintf(text, sizeof(text), "%s patterns  chord %d %s uses slot %d  tempo %.1f", mode_name(mode_), key, name,
                  current + 1, controller_.player().bpm());
    controller_.show(text);
    std::snprintf(text, sizeof(text), "1-9 edit slot  shift 1-9 use slot for chord %d  up down tempo  %s to play", key,
                  mode_name(mode_));
    controller_.show(text);
    for (int slot = 0; slot < NUM_SLOTS; ++slot) {
        char users[USERS_SIZE];
        write_users(patterns, slot, users);
        const int length =
            std::snprintf(text, sizeof(text), "%c%d  %2d steps  chords %-19s", slot == current ? '*' : ' ', slot + 1,
                          patterns.pattern(slot).length, users);
        write_summary(patterns.pattern(slot), mode_, text + length, sizeof(text) - length);
        controller_.show(text);
    }
}

void PatternPage::show_steps() {
    char users[USERS_SIZE];
    write_users(book(), slot_, users);
    char text[TEXT_SIZE];
    std::snprintf(text, sizeof(text), "%s slot %d  chords %s  step %d/%d", mode_name(mode_), slot_ + 1, users,
                  step_ + 1, draft_.length);
    controller_.show(text);
    std::snprintf(text, sizeof(text), "%s1-6 strings  enter next  shift 4 6 move  loop rest  shift loop delete",
                  mode_ == Mode::Strum ? "up down strum  " : "");
    controller_.show(text);
    std::snprintf(text, sizeof(text), "8 %s  9 choose chords  shift enter save  stop discard",
                  listening_ ? "stop listening" : "listen");
    controller_.show(text);

    // The grid has one column per step and one row per string.
    int length = std::snprintf(text, sizeof(text), "%*s", GRID_LABEL, "");
    for (int i = 0; i < draft_.length; ++i) {
        length += std::snprintf(text + length, sizeof(text) - length, "%*d", GRID_COLUMN, i + 1);
    }
    controller_.show(text);
    for (int number = 1; number <= NUM_STRINGS; ++number) {
        length = std::snprintf(text, sizeof(text), "%d %-*s", number, GRID_LABEL - 2,
                               STRING_NAMES[string_index(number)]);
        for (int i = 0; i < draft_.length; ++i) {
            length += std::snprintf(text + length, sizeof(text) - length, "%*c", GRID_COLUMN,
                                    grid_mark(draft_.steps[i], number));
        }
        controller_.show(text);
    }
    std::snprintf(text, sizeof(text), "%*s", GRID_LABEL + GRID_COLUMN * (step_ + 1), "^");
    controller_.show(text);
}

void PatternPage::show_copy() {
    char users[USERS_SIZE];
    write_users(book(), slot_, users);
    char text[TEXT_SIZE];
    std::snprintf(text, sizeof(text), "%s slot %d  chords %s", mode_name(mode_), slot_ + 1, users);
    controller_.show(text);
    controller_.show("1-9 point a chord at this slot  loop all  enter back to editing");
}
