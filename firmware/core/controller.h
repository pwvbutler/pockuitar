// Turns key presses into changes to the player, the chord book and the pages.
//
// The controller owns the pages, the play page and the keys that work across
// them. A key the current page does not use keeps its meaning from every page:
// space stops, the chord page key opens the chord page, and the mode keys switch
// mode and go back to playing. Pressing the arp or strum key while playing in
// that mode opens its pattern page. Shift note turns tremolo picking on or off in
// note mode, and from any other mode or page switches to note mode with tremolo
// on. Pressing the note key while playing in note mode opens the scale page,
// and shift and the chord page key open the sound page or leave it.
//
// The play page plays a chord on its pattern for keys 1 to 9, or a note in note
// mode. In strum and arp mode up and down switch the last chord played to the
// next or previous pattern slot. In note mode up and down change the octave.
// With tremolo on, a number key picks its note over and over until another note,
// the same key again, or stop. Shift up and shift down change the tempo. Enter
// stops playing.
//
// Shift enter on the play page stops playing and saves the settings: the key and
// the other chord and scale choices, every chord, scale and pattern edit, the
// sound settings, the tempo and the mode. The loop is not saved.
//
// The loop key works the looper: a tap moves it to its next state, and shift and
// the loop key stand in for holding it, which stops playback or erases the loop.
// Closing a loop stops live playing, so that the loop takes over from it.
//
// Shift latches: it makes the next key shifted, and pressing it again cancels.
//
// Messages are handed to the show function as text with no final newline. This
// file has no hardware dependencies.

#pragma once

#include "core/chord_page.h"
#include "core/chords.h"
#include "core/keys.h"
#include "core/looper.h"
#include "core/page.h"
#include "core/pattern_page.h"
#include "core/patterns.h"
#include "core/player.h"
#include "core/scale_page.h"
#include "core/screen.h"
#include "core/sound_page.h"

using Show = void (*)(const char* text);
// Keeps saved settings for next time. Returns false if they could not be kept.
using Store = bool (*)(const uint8_t* data, std::size_t size);

class Controller;

class PlayPage final : public Page {
public:
    explicit PlayPage(Controller& controller) : controller_(controller) {}

    bool handle(const KeyPress& press, bool shifted) override;
    const char* label() const override;
    void draw(Screen& screen) const override;

    // Forgets the last chord or note shown.
    void clear();
    // Shows a message in place of the last chord or note.
    void notice(const char* message);

private:
    void show_chord(int number);
    void play_note(int number);
    void change_slot(int slots);
    void change_octave(int octaves);

    Controller& controller_;
    // The last chord or note played, as the bottom two lines of the screen.
    char shown_[2][SCREEN_COLUMNS + 1] = {};
};

class Controller {
public:
    Controller(Player& player, ChordBook& book, PatternBook& arps, PatternBook& strums, Looper& looper, Show show)
        : player_(player), book_(book), arps_(arps), strums_(strums), looper_(looper), show_(show) {}

    // The pages refer back to the controller, so it cannot be copied.
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    void handle(const KeyPress& press);
    void draw(Screen& screen) const;

    // The number of bytes that saved settings take.
    static constexpr std::size_t SETTINGS_SIZE =
        ChordBook::SAVED_SIZE + 2 * PatternBook::SAVED_SIZE + 4 * SoundPage::NUM_SETTINGS + 4 + 1;
    // Gives shift enter somewhere to save to. Without it shift enter only stops.
    void set_store(Store store) { store_ = store; }
    // Writes the settings into out, which holds SETTINGS_SIZE bytes.
    void pack_settings(uint8_t* out) const;
    // Takes up saved settings. Returns false, changing nothing, if the size is
    // wrong. Call before anything is played.
    bool load_settings(const uint8_t* data, std::size_t size);
    // Shows a message on the play page.
    void notice(const char* message);
    // Stops playing and saves the settings.
    void save();

    // For the pages.

    Player& player() { return player_; }
    ChordBook& book() { return book_; }
    const ChordBook& book() const { return book_; }
    // The patterns for strum or arp mode.
    PatternBook& patterns(Mode mode) { return mode == Mode::Arp ? arps_ : strums_; }
    void show(const char* text) const { show_(text); }

    // The chord key last played, or 1 before any is played.
    int last_key() const { return last_key_; }
    // Plays a chord key on its patterns and remembers it.
    void play_key(int number);
    // Plays the chord of the key last played on its patterns.
    void play_last();
    // The current shape of the chord key last played, or of key 1 before any is
    // played.
    Shape preview_chord() const;
    // Whether number keys tremolo pick their notes in note mode.
    bool tremolo() const { return tremolo_; }
    // Whether the next key is shifted.
    bool shifted() const { return shift_; }

    void stop();
    // Switches mode and goes back to playing. Choosing the mode again while
    // playing in it opens its pattern page or the scale page, and choosing note
    // mode on the scale page goes back to playing.
    void set_mode(Mode mode);
    // Leaves the current page for the play page, keeping the mode.
    void back_to_play();
    // Moves the tempo up or down, by a large step if coarse and by one beat per
    // minute if not.
    void step_tempo(int direction, bool coarse = true);

private:
    void shift_note();
    void loop_key(bool shifted);
    void open_sound();

    Player& player_;
    ChordBook& book_;
    PatternBook& arps_;
    PatternBook& strums_;
    Looper& looper_;
    Show show_;
    Store store_ = nullptr;
    // Settings on their way to be saved.
    uint8_t settings_[SETTINGS_SIZE] = {};

    PlayPage play_page_{*this};
    ChordPage chord_page_{*this};
    ScalePage scale_page_{*this};
    SoundPage sound_page_{*this};
    PatternPage pattern_page_{*this};
    Page* page_ = &play_page_;

    bool shift_ = false;
    int last_key_ = 1;
    bool tremolo_ = false;
};
