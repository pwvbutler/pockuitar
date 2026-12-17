#include "core/controller.h"

#include <cstdio>

namespace {

// Beats per minute that coarse and fine tempo changes move by.
constexpr double TEMPO_STEP = 5.0;
constexpr double FINE_TEMPO_STEP = 1.0;

constexpr const char* MODE_LABELS[] = {"strum", "arp", "note"};

const char* mode_label(Mode mode) {
    return MODE_LABELS[static_cast<int>(mode)];
}

// What the looper is doing, in the order of LoopState, as a message and as a
// mark at the right of the key line.
constexpr const char* LOOP_MESSAGES[] = {"loop erased", "loop recording", "loop playing", "loop stopped"};
constexpr const char* LOOP_MARKS[] = {"", "rec", "loop", "(loop)"};

}  // namespace

bool PlayPage::handle(const KeyPress& press, bool shifted) {
    const Mode mode = controller_.player().mode();
    switch (press.action) {
        case Action::Number:
            if (mode == Mode::Note) {
                play_note(press.number);
            } else {
                controller_.play_key(press.number);
                show_chord(press.number);
            }
            return true;
        case Action::Up:
        case Action::Down: {
            const int direction = press.action == Action::Up ? 1 : -1;
            if (shifted) {
                controller_.step_tempo(direction);
            } else if (mode == Mode::Note) {
                change_octave(direction);
            } else {
                change_slot(direction);
            }
            return true;
        }
        case Action::Enter:
            if (shifted) {
                controller_.save();
            } else {
                controller_.stop();
            }
            return true;
        default:
            return false;
    }
}

const char* PlayPage::label() const {
    return mode_label(controller_.player().mode());
}

void PlayPage::draw(Screen& screen) const {
    std::snprintf(screen.line[2], sizeof(screen.line[2]), "%s", shown_[0]);
    std::snprintf(screen.line[3], sizeof(screen.line[3]), "%s", shown_[1]);
}

void PlayPage::clear() {
    shown_[0][0] = '\0';
    shown_[1][0] = '\0';
}

void PlayPage::notice(const char* message) {
    clear();
    std::snprintf(shown_[0], sizeof(shown_[0]), "%s", message);
}

void PlayPage::show_chord(int number) {
    const ChordBook& book = controller_.book();
    const int degree = book.degree_for_key(number);
    char name[CHORD_NAME_SIZE];
    book.chord_name(degree, name, sizeof(name));
    const Shape shape = book.shape(degree);

    char frets[FRETS_SIZE];
    format_frets(shape, frets);
    std::snprintf(shown_[0], sizeof(shown_[0]), "%d %s", number, name);
    std::snprintf(shown_[1], sizeof(shown_[1]), "%s", frets);

    char text[48];
    std::snprintf(text, sizeof(text), "%d %-6s%s", number, name, frets);
    controller_.show(text);
}

void PlayPage::play_note(int number) {
    Player& player = controller_.player();
    const int midi = controller_.book().note_for_key(number);
    char name[NOTE_NAME_SIZE];
    note_name(midi, name, sizeof(name));
    const char* action = "";
    if (!controller_.tremolo()) {
        player.play_note(midi);
    } else if (player.tremolo_midi() == midi) {
        player.stop_tremolo();
        action = " stop";
    } else {
        player.start_tremolo(midi);
        action = " tremolo";
    }
    const int string = NUM_STRINGS - place_note(midi);
    std::snprintf(shown_[0], sizeof(shown_[0]), "%d %s%s", number, name, action);
    std::snprintf(shown_[1], sizeof(shown_[1]), "string %d", string);

    char text[48];
    std::snprintf(text, sizeof(text), "%d %-4s on string %d%s", number, name, string, action);
    controller_.show(text);
}

void PlayPage::change_slot(int slots) {
    PatternBook& patterns = controller_.patterns(controller_.player().mode());
    const int key = controller_.last_key();
    patterns.assign(key, patterns.slot_for_key(key) + slots);
    if (controller_.player().playing()) {
        controller_.play_last();
    }
    const ChordBook& book = controller_.book();
    char name[CHORD_NAME_SIZE];
    book.chord_name(book.degree_for_key(key), name, sizeof(name));

    char text[48];
    std::snprintf(text, sizeof(text), "%d %s  %s slot %d", key, name, mode_label(controller_.player().mode()),
                  patterns.slot_for_key(key) + 1);
    controller_.show(text);
}

void PlayPage::change_octave(int octaves) {
    ChordBook& book = controller_.book();
    if (!book.change_octave(octaves)) {
        controller_.show("no more octaves that way");
        return;
    }
    int low, high;
    book.note_range(&low, &high);
    char from[NOTE_NAME_SIZE];
    char to[NOTE_NAME_SIZE];
    note_name(low, from, sizeof(from));
    note_name(high, to, sizeof(to));
    clear();
    std::snprintf(shown_[0], sizeof(shown_[0]), "%s to %s", from, to);

    char text[48];
    std::snprintf(text, sizeof(text), "octave %+d  notes %s to %s", book.octave(), from, to);
    controller_.show(text);
}

void Controller::handle(const KeyPress& press) {
    if (press.action == Action::Shift) {
        shift_ = !shift_;
        show(shift_ ? "shift" : "shift off");
        return;
    }
    const bool shifted = shift_;
    shift_ = false;

    if (press.action == Action::ChordPage && shifted) {
        if (page_ == &sound_page_) {
            back_to_play();
        } else {
            open_sound();
        }
        return;
    }
    if (page_->handle(press, shifted)) {
        return;
    }
    switch (press.action) {
        case Action::ChordPage:
            page_->leave();
            page_ = &chord_page_;
            chord_page_.open();
            break;
        case Action::Strum:
            set_mode(Mode::Strum);
            break;
        case Action::Arp:
            set_mode(Mode::Arp);
            break;
        case Action::Note:
            if (shifted) {
                shift_note();
            } else {
                set_mode(Mode::Note);
            }
            break;
        case Action::Stop:
            stop();
            break;
        case Action::Loop:
            loop_key(shifted);
            break;
        default:
            break;
    }
}

void Controller::draw(Screen& screen) const {
    screen = {};
    char key[KEY_NAME_SIZE];
    book_.key_name(key, sizeof(key));
    const char* mark = LOOP_MARKS[static_cast<int>(looper_.state())];
    if (mark[0] == '\0') {
        std::snprintf(screen.line[0], sizeof(screen.line[0]), "%s", key);
    } else {
        std::snprintf(screen.line[0], sizeof(screen.line[0]), "%-15s%6s", key, mark);
    }
    std::snprintf(screen.line[1], sizeof(screen.line[1]), "%s%s", page_->label(), shift_ ? "  shift" : "");
    page_->draw(screen);
}

void Controller::play_key(int number) {
    last_key_ = number;
    play_last();
}

void Controller::play_last() {
    player_.play(preview_chord(), arps_.pattern_for_key(last_key_), strums_.pattern_for_key(last_key_));
}

Shape Controller::preview_chord() const {
    return book_.shape_for_key(last_key_);
}

void Controller::open_sound() {
    const bool resume = page_->leave();
    page_ = &sound_page_;
    if (resume) {
        play_last();
    }
    sound_page_.open();
}

void Controller::stop() {
    player_.stop();
    show("stop");
}

void Controller::notice(const char* message) {
    play_page_.notice(message);
    show(message);
}

void Controller::save() {
    if (store_ == nullptr) {
        stop();
        return;
    }
    player_.stop();
    pack_settings(settings_);
    notice(store_(settings_, SETTINGS_SIZE) ? "saved" : "save failed");
}

void Controller::pack_settings(uint8_t* out) const {
    ByteWriter writer(out);
    book_.save(writer);
    arps_.save(writer);
    strums_.save(writer);
    for (int i = 0; i < SoundPage::NUM_SETTINGS; ++i) {
        writer.u32(static_cast<uint32_t>(sound_page_.value(i)));
    }
    // The tempo in thousandths of a beat per minute.
    writer.u32(static_cast<uint32_t>(player_.bpm() * 1000.0 + 0.5));
    writer.u8(static_cast<uint8_t>(player_.mode()));
}

bool Controller::load_settings(const uint8_t* data, std::size_t size) {
    if (size != SETTINGS_SIZE) {
        return false;
    }
    ByteReader reader(data);
    book_.load(reader);
    arps_.load(reader);
    strums_.load(reader);
    for (int i = 0; i < SoundPage::NUM_SETTINGS; ++i) {
        sound_page_.set_value(i, static_cast<int>(reader.u32()));
    }
    player_.set_tempo(reader.u32() / 1000.0);
    const uint8_t mode = reader.u8();
    if (mode <= static_cast<uint8_t>(Mode::Note)) {
        player_.set_mode(static_cast<Mode>(mode));
    }
    return true;
}

void Controller::set_mode(Mode mode) {
    if (page_ == &play_page_ && mode == player_.mode()) {
        if (mode == Mode::Note) {
            page_ = &scale_page_;
            scale_page_.open();
        } else {
            page_ = &pattern_page_;
            pattern_page_.open(mode);
        }
        return;
    }
    if (mode == Mode::Note && page_ == &scale_page_) {
        // The scale page is part of note mode, so tremolo stays as it was.
        back_to_play();
        return;
    }
    const bool resume = page_->leave();
    page_ = &play_page_;
    play_page_.clear();
    tremolo_ = false;
    player_.stop_tremolo();
    if (mode == Mode::Note) {
        player_.stop();
    }
    player_.set_mode(mode);
    // Leaving an edit plays the chord again on its own patterns if it was playing.
    if (resume && mode != Mode::Note) {
        play_last();
    }

    char text[16];
    std::snprintf(text, sizeof(text), "mode %s", mode_label(mode));
    show(text);
}

void Controller::back_to_play() {
    page_->leave();
    page_ = &play_page_;
    char text[16];
    std::snprintf(text, sizeof(text), "mode %s", mode_label(player_.mode()));
    show(text);
}

void Controller::step_tempo(int direction, bool coarse) {
    player_.set_tempo(player_.bpm() + direction * (coarse ? TEMPO_STEP : FINE_TEMPO_STEP));
    char text[24];
    std::snprintf(text, sizeof(text), "tempo %.1f", player_.bpm());
    show(text);
}

// Turns tremolo on or off in note mode, or switches to note mode with tremolo on.
void Controller::shift_note() {
    const bool note_page = page_ == &play_page_ || (page_ == &scale_page_ && !scale_page_.editing());
    if (player_.mode() == Mode::Note && note_page) {
        page_ = &play_page_;
        tremolo_ = !tremolo_;
        player_.stop_tremolo();
    } else {
        set_mode(Mode::Note);
        tremolo_ = true;
    }
    show(tremolo_ ? "tremolo on" : "tremolo off");
}

void Controller::loop_key(bool shifted) {
    const LoopState before = looper_.state();
    if (shifted && before == LoopState::Empty) {
        show("loop is empty");
        return;
    }
    // Nothing changes if the player's queue is full.
    if (!(shifted ? looper_.hold() : looper_.tap())) {
        return;
    }
    const LoopState state = looper_.state();
    const char* message = LOOP_MESSAGES[static_cast<int>(state)];
    char text[48];
    if (before == LoopState::Recording && state == LoopState::Playing) {
        player_.stop();
        std::snprintf(text, sizeof(text), "%s%s", message, looper_.full() ? "  full, later changes left out" : "");
    } else if ((before == LoopState::Playing || before == LoopState::Stopped) && state != LoopState::Empty) {
        // The length is only known once the audio side has closed the loop.
        std::snprintf(text, sizeof(text), "%s  %.1f s", message, looper_.seconds());
    } else {
        std::snprintf(text, sizeof(text), "%s", message);
    }
    show(text);
}
