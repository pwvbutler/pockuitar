// Runs the controller and player on the host and prints every message and every
// call on the string banks, with the sample it happens at, so they can be
// compared with the Python version. Calls on the looper's bank start with loop.
// This file stands in for the string bank and makes no sound.
//
// Each line of input is "render" and a number of samples, "screen" to print what
// the display shows, or a key: 1 to 9, chord_page, arp, strum, note, shift, up,
// down, loop, enter or stop.
//
// Build and run from the firmware folder with:
//   clang++ -O2 -std=c++17 -I. tests/controller_host.cpp core/controller.cpp core/chord_page.cpp core/looper.cpp core/pattern_page.cpp
//       core/scale_page.cpp core/sound_page.cpp core/player.cpp core/patterns.cpp core/chords.cpp -o controller_host
//   ./controller_host < keys.txt

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "core/controller.h"

namespace {

long long now = 0;
// Whether the looper is rendering, so that its bank moves the clock.
bool loop_clock = false;

StringBank live_bank;
StringBank loop_bank;

// Marks the calls made on the looper's bank.
const char* owner(const StringBank* bank) {
    return bank == &loop_bank ? "loop " : "";
}

}  // namespace

void StringBank::init(int sample_rate) {
    sample_rate_ = sample_rate;
}

void StringBank::pluck(int string, int midi, int32_t velocity) {
    std::printf("%s%lld pluck %d %d %d\n", owner(this), now, string, midi, static_cast<int>(velocity));
}

void StringBank::slide(int string, int midi) {
    std::printf("%s%lld slide %d %d\n", owner(this), now, string, midi);
}

void StringBank::damp(int string) {
    std::printf("%s%lld damp %d\n", owner(this), now, string);
}

void StringBank::set_sustain(float seconds) {
    if (sustain_ == seconds) {
        return;
    }
    sustain_ = seconds;
    std::printf("%s%lld set sustain %d\n", owner(this), now, static_cast<int>(seconds * 1000.0f + 0.5f));
}

void StringBank::set_brightness(int32_t q15) {
    if (brightness_ == q15) {
        return;
    }
    brightness_ = q15;
    std::printf("%s%lld set brightness %d\n", owner(this), now, static_cast<int>(q15));
}

void StringBank::set_damping(int32_t q15) {
    if (damping_ == q15) {
        return;
    }
    damping_ = q15;
    std::printf("%s%lld set damping %d\n", owner(this), now, static_cast<int>(q15));
}

void StringBank::set_position(int32_t q15) {
    if (position_ == q15) {
        return;
    }
    position_ = q15;
    std::printf("%s%lld set position %d\n", owner(this), now, static_cast<int>(q15));
}

void StringBank::render(int32_t*, int count) {
    if ((this == &loop_bank) == loop_clock) {
        now += count;
    }
}

namespace {

void show(const char* text) {
    std::printf("show %s\n", text);
}

KeyPress read_key(const std::string& word) {
    struct Name {
        const char* name;
        Action action;
    };
    constexpr Name NAMES[] = {
        {"chord_page", Action::ChordPage}, {"arp", Action::Arp},     {"strum", Action::Strum},
        {"note", Action::Note},            {"shift", Action::Shift}, {"up", Action::Up},
        {"down", Action::Down},            {"enter", Action::Enter}, {"stop", Action::Stop},
        {"loop", Action::Loop},
    };
    if (word.size() == 1 && word[0] >= '1' && word[0] <= '9') {
        return {Action::Number, word[0] - '0'};
    }
    for (const Name& name : NAMES) {
        if (word == name.name) {
            return {name.action, 0};
        }
    }
    return {};
}

}  // namespace

int main(int argc, char** argv) {
    const int rate = argc > 1 ? std::atoi(argv[1]) : 48000;
    static Player player(live_bank);
    static Player loop_player(loop_bank);
    static Looper looper(player, loop_player);
    static ChordBook book;
    static PatternBook arps = arp_book();
    static PatternBook strums = strum_book();
    static Controller controller(player, book, arps, strums, looper, show);
    live_bank.init(rate);
    loop_bank.init(rate);
    player.init(90.0, DEFAULT_LEAD_LEVEL, DEFAULT_OUTPUT_LEVEL);
    loop_player.init(90.0, DEFAULT_LEAD_LEVEL);
    int32_t level = player.output_level();
    std::vector<int32_t> samples;
    std::vector<int32_t> loop_samples;

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string op;
        in >> op;
        if (op == "render") {
            int count = 0;
            in >> count;
            samples.resize(count);
            loop_samples.resize(count);
            // The loop renders from the same sample as the live player.
            const long long start = now;
            player.render(samples.data(), count);
            const long long end = now;
            now = start;
            loop_clock = true;
            looper.render(loop_samples.data(), count);
            loop_clock = false;
            now = end;
            if (player.output_level() != level) {
                level = player.output_level();
                std::printf("%lld level %d\n", now, static_cast<int>(level));
            }
        } else if (op == "screen") {
            Screen screen;
            controller.draw(screen);
            for (const auto& row : screen.line) {
                std::printf("screen |%s\n", row);
            }
        } else {
            const KeyPress press = read_key(op);
            if (press.action != Action::None) {
                controller.handle(press);
            }
        }
    }
    return 0;
}
