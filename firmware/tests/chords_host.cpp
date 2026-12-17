// Runs chord book operations on the host and prints the result, so it can be
// compared with the Python version.
//
// Each line of input is an operation and its numbers, for example "change_key 1"
// or "move_fret 0 5 1". After each line the program prints whether the operation
// succeeded and then everything the chord book plays.
//
// Build and run from the firmware folder with:
//   clang++ -O2 -std=c++17 -I. tests/chords_host.cpp core/chords.cpp -o chords_host
//   ./chords_host < operations.txt

#include <cstdio>
#include <cstring>

#include "core/chords.h"

namespace {

bool apply(ChordBook& book, const char* op, const int* n, const ScaleNotes& notes) {
    if (std::strcmp(op, "change_key") == 0) {
        book.change_key(n[0]);
    } else if (std::strcmp(op, "set_root") == 0) {
        book.set_root(n[0]);
    } else if (std::strcmp(op, "set_preset") == 0) {
        book.set_preset(n[0]);
    } else if (std::strcmp(op, "change_octave") == 0) {
        return book.change_octave(n[0]);
    } else if (std::strcmp(op, "set_scale") == 0) {
        book.set_scale(n[0]);
    } else if (std::strcmp(op, "store_scale") == 0) {
        book.store_scale(n[0], notes);
    } else if (std::strcmp(op, "reset") == 0) {
        book.reset(n[0]);
    } else if (std::strcmp(op, "move_fret") == 0) {
        return book.move_fret(n[0], n[1], n[2]);
    } else if (std::strcmp(op, "move_shape") == 0) {
        return book.move_shape(n[0], n[1]);
    } else if (std::strcmp(op, "toggle_mute") == 0) {
        return book.toggle_mute(n[0], n[1]);
    }
    return true;
}

void dump(const ChordBook& book, bool ok) {
    char key[KEY_NAME_SIZE];
    book.key_name(key, sizeof(key));
    std::printf("%d|%s|%d|%d", ok ? 1 : 0, key, book.octave(), book.preset());
    for (int number = 1; number <= NUM_NUMBER_KEYS; ++number) {
        const int degree = book.degree_for_key(number);
        char name[CHORD_NAME_SIZE];
        book.chord_name(degree, name, sizeof(name));
        std::printf("|%s:%d:", name, book.is_edited(degree) ? 1 : 0);
        const Shape shape = book.shape(degree);
        for (int s = 0; s < NUM_STRINGS; ++s) {
            const int midi = string_note(shape, s);
            std::printf("%d,", midi);
        }
        std::printf("%d,%d", bass_string(shape), top_string(shape));
        const int note = book.note_for_key(number);
        char note_text[NOTE_NAME_SIZE];
        note_name(note, note_text, sizeof(note_text));
        std::printf(":%s:%d", note_text, place_note(note));
    }
    for (int slot = 0; slot < NUM_SCALES; ++slot) {
        std::printf("|%s:%d:", book.scale_name(slot), book.is_scale_edited(slot) ? 1 : 0);
        for (int note : book.scale_notes(slot)) {
            std::printf("%d,", note);
        }
    }
    std::printf("\n");
}

}  // namespace

int main() {
    ChordBook book;
    char line[256];
    while (std::fgets(line, sizeof(line), stdin) != nullptr) {
        char op[32] = {};
        int n[10] = {};
        const int count = std::sscanf(line, "%31s %d %d %d %d %d %d %d %d %d %d", op, &n[0], &n[1], &n[2], &n[3],
                                      &n[4], &n[5], &n[6], &n[7], &n[8], &n[9]);
        if (count < 1) {
            continue;
        }
        // store_scale takes a slot followed by nine notes.
        ScaleNotes notes;
        for (int i = 0; i < NUM_NUMBER_KEYS; ++i) {
            notes[i] = static_cast<int8_t>(n[i + 1]);
        }
        dump(book, apply(book, op, n, notes));
    }
    return 0;
}
