// Runs the player on the host and prints every call it makes on the string bank,
// with the sample it happens at, so the timing can be compared with the Python
// version. This file stands in for the string bank and makes no sound.
//
// Each line of input is a control call and its numbers, or "render" and a number
// of samples. A shape is six frets with x for muted. A pattern is its length
// followed by each step as a roll letter T, D or U and six characters of . p h
// or l for a string left alone, plucked, hammered on or pulled off.
//
// Build and run from the firmware folder with:
//   clang++ -O2 -std=c++17 -I. tests/player_host.cpp core/player.cpp core/patterns.cpp core/chords.cpp -o player_host
//   ./player_host < calls.txt

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "core/player.h"

namespace {

long long now = 0;

}  // namespace

void StringBank::init(int sample_rate) {
    sample_rate_ = sample_rate;
}

void StringBank::pluck(int string, int midi, int32_t velocity) {
    std::printf("%lld pluck %d %d %d\n", now, string, midi, static_cast<int>(velocity));
}

void StringBank::slide(int string, int midi) {
    std::printf("%lld slide %d %d\n", now, string, midi);
}

void StringBank::damp(int string) {
    std::printf("%lld damp %d\n", now, string);
}

void StringBank::set_sustain(float) {}
void StringBank::set_brightness(int32_t) {}
void StringBank::set_damping(int32_t) {}
void StringBank::set_position(int32_t) {}

void StringBank::render(int32_t*, int count) {
    now += count;
}

namespace {

Shape read_shape(std::istream& in) {
    Shape shape;
    for (int8_t& fret : shape) {
        std::string word;
        in >> word;
        fret = word == "x" ? MUTED : static_cast<int8_t>(std::atoi(word.c_str()));
    }
    return shape;
}

Step read_step(std::istream& in) {
    std::string word;
    in >> word;
    Step step;
    step.roll = word[0] == 'D' ? Roll::Down : (word[0] == 'U' ? Roll::Up : Roll::Together);
    for (int s = 0; s < NUM_STRINGS; ++s) {
        const char mark = word[s + 1];
        step.strings[s] = mark == 'p'   ? Articulation::Pluck
                          : mark == 'h' ? Articulation::Hammer
                          : mark == 'l' ? Articulation::Pull
                                        : Articulation::None;
    }
    return step;
}

Pattern read_pattern(std::istream& in) {
    int length = 0;
    in >> length;
    Pattern pattern;
    pattern.length = static_cast<uint8_t>(length);
    for (int i = 0; i < length; ++i) {
        pattern.steps[i] = read_step(in);
    }
    return pattern;
}

}  // namespace

int main(int argc, char** argv) {
    const int rate = argc > 1 ? std::atoi(argv[1]) : 48000;
    static StringBank bank;
    static Player player(bank);
    bank.init(rate);
    player.init(90.0);
    std::vector<int32_t> samples;

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string op;
        in >> op;
        int number = 0;
        if (op == "render") {
            in >> number;
            samples.resize(number);
            player.render(samples.data(), number);
        } else if (op == "mode") {
            in >> number;
            player.set_mode(static_cast<Mode>(number));
        } else if (op == "play") {
            const Shape shape = read_shape(in);
            const Pattern arp = read_pattern(in);
            const Pattern strum = read_pattern(in);
            player.play(shape, arp, strum);
        } else if (op == "stop") {
            player.stop();
        } else if (op == "tempo") {
            double bpm = 0;
            in >> bpm;
            player.set_tempo(bpm);
        } else if (op == "note") {
            in >> number;
            player.play_note(number);
        } else if (op == "step") {
            const Shape shape = read_shape(in);
            player.play_step(shape, read_step(in));
        } else if (op == "tremolo") {
            in >> number;
            player.start_tremolo(number);
        } else if (op == "stop_tremolo") {
            player.stop_tremolo();
        } else if (op == "lead") {
            in >> number;
            player.set_lead_level(number);
        }
    }
    return 0;
}
