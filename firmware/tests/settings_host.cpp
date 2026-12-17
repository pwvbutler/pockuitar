// Checks that saved settings come back as they were and that damaged records are
// rejected. Prints each failure and exits with 1 if there is any. This file
// stands in for the string bank and makes no sound.
//
// Build and run from the firmware folder with:
//   clang++ -O2 -std=c++17 -I. tests/settings_host.cpp core/controller.cpp core/chord_page.cpp core/looper.cpp core/pattern_page.cpp
//       core/scale_page.cpp core/sound_page.cpp core/player.cpp core/patterns.cpp core/chords.cpp core/record.cpp -o settings_host
//   ./settings_host

#include <cstdio>
#include <cstring>

#include "core/controller.h"
#include "core/record.h"

void StringBank::init(int sample_rate) {
    sample_rate_ = sample_rate;
}
void StringBank::pluck(int, int, int32_t) {}
void StringBank::slide(int, int) {}
void StringBank::damp(int) {}
void StringBank::set_sustain(float) {}
void StringBank::set_brightness(int32_t) {}
void StringBank::set_damping(int32_t) {}
void StringBank::set_position(int32_t) {}
void StringBank::render(int32_t*, int) {}

namespace {

int failures = 0;
uint8_t stored[Controller::SETTINGS_SIZE];
int stores = 0;

void check(bool passed, const char* what) {
    if (!passed) {
        std::printf("failed: %s\n", what);
        ++failures;
    }
}

bool store(const uint8_t* data, std::size_t size) {
    std::memcpy(stored, data, size);
    ++stores;
    return true;
}

void show(const char*) {}

// Everything a controller works on, started as at power on.
struct Synth {
    StringBank bank;
    StringBank loop_bank;
    Player player{bank};
    Player loop_player{loop_bank};
    Looper looper{player, loop_player};
    ChordBook book;
    PatternBook arps = arp_book();
    PatternBook strums = strum_book();
    Controller controller{player, book, arps, strums, looper, show};

    Synth() {
        bank.init(48000);
        loop_bank.init(48000);
        player.init(90.0);
        loop_player.init(90.0);
    }

    // Presses a key and lets the player carry out what it was sent.
    void press(Action action, int number = 0) {
        controller.handle({action, number});
        int32_t sample;
        player.render(&sample, 1);
    }
};

}  // namespace

int main() {
    static Synth first;
    first.controller.set_store(store);

    // Change something of each kind that is saved.
    first.book.change_key(3);
    first.book.move_fret(0, 0, 1);
    ScaleNotes notes = first.book.scale_notes(2);
    ++notes[1];
    first.book.store_scale(2, notes);
    Pattern pattern = first.arps.pattern(4);
    pattern.length = 3;
    first.arps.set_pattern(4, pattern);
    first.strums.assign(2, 7);
    first.press(Action::Shift);
    first.press(Action::ChordPage);
    first.press(Action::Up);
    first.press(Action::Enter);
    first.press(Action::Arp);
    first.press(Action::Shift);
    first.press(Action::Up);
    first.press(Action::Shift);
    first.press(Action::Enter);
    check(stores == 1, "shift enter saves");

    static Synth second;
    check(!second.controller.load_settings(stored, sizeof(stored) - 1), "a wrong size is refused");
    check(second.controller.load_settings(stored, sizeof(stored)), "saved settings load");
    static uint8_t again[Controller::SETTINGS_SIZE];
    second.controller.pack_settings(again);
    check(std::memcmp(stored, again, sizeof(stored)) == 0, "loaded settings pack the same");
    check(second.book.key() == 3, "key");
    check(second.book.scale_notes(2) == notes, "scale edit");
    check(second.arps.pattern(4).length == 3, "pattern edit");
    check(second.strums.slot_for_key(2) == 7, "pattern assignment");
    check(second.player.bpm() == 95.0, "tempo");
    check(second.player.mode() == Mode::Arp, "mode");

    static Synth plain;
    plain.press(Action::Shift);
    plain.press(Action::Enter);
    check(stores == 1, "shift enter without a store does not save");

    static uint8_t record[4096];
    std::memcpy(record + RECORD_HEADER_SIZE, stored, sizeof(stored));
    seal_record(record, sizeof(stored), 7);
    std::size_t size = 0;
    uint32_t sequence = 0;
    check(check_record(record, sizeof(record), &size, &sequence) && size == sizeof(stored) && sequence == 7,
          "a sealed record is accepted");
    record[RECORD_HEADER_SIZE + 100] ^= 1;
    check(!check_record(record, sizeof(record), &size, &sequence), "a changed record is rejected");
    std::memset(record, 0xFF, sizeof(record));
    check(!check_record(record, sizeof(record), &size, &sequence), "erased flash is rejected");

    std::printf("settings take %zu bytes, %d failures\n", sizeof(stored), failures);
    return failures == 0 ? 0 : 1;
}
