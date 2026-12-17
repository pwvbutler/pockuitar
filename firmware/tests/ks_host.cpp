// Renders plucked strings on the host and writes the samples to a file as raw
// 32 bit integers, so the result can be compared with the Python version.
//
// Each pluck is given as string:midi@milliseconds:velocity, with the velocity
// optional and 1.0 if left out, for example 0:45@0 or 3:55@250:0.8. A string
// plucked at velocity 1.0 peaks at about 8192 in the output.
//
// Build and run from the firmware folder with:
//   clang++ -O2 -std=c++17 -I. tests/ks_host.cpp core/string_bank.cpp -o ks_host
//   ./ks_host seconds output_file pluck [pluck ...]

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "core/string_bank.h"

namespace {

constexpr int RATE = 48000;

struct Pluck {
    int sample;
    int string;
    int midi;
    int32_t velocity;
};

bool parse(const char* text, Pluck* pluck) {
    int string, midi, ms;
    float velocity = 1.0f;
    if (std::sscanf(text, "%d:%d@%d:%f", &string, &midi, &ms, &velocity) < 3) {
        return false;
    }
    if (string < 0 || string >= NUM_STRINGS) {
        return false;
    }
    pluck->sample = ms * RATE / 1000;
    pluck->string = string;
    pluck->midi = midi;
    pluck->velocity = static_cast<int32_t>(velocity * static_cast<float>(Q15_ONE));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: ks_host seconds output_file pluck [pluck ...]\n");
        return 1;
    }
    const int total = static_cast<int>(std::atof(argv[1]) * RATE);
    std::vector<Pluck> plucks;
    for (int i = 3; i < argc; ++i) {
        Pluck pluck;
        if (!parse(argv[i], &pluck)) {
            std::fprintf(stderr, "bad pluck: %s\n", argv[i]);
            return 1;
        }
        plucks.push_back(pluck);
    }
    std::stable_sort(plucks.begin(), plucks.end(),
                     [](const Pluck& a, const Pluck& b) { return a.sample < b.sample; });

    static StringBank bank;
    bank.init(RATE);

    std::vector<int32_t> samples(total);
    const int block = 256;
    size_t next = 0;
    int done = 0;
    while (done < total) {
        while (next < plucks.size() && plucks[next].sample <= done) {
            bank.pluck(plucks[next].string, plucks[next].midi, plucks[next].velocity);
            ++next;
        }
        // Render up to the next pluck, or one block, whichever comes first.
        int count = std::min(block, total - done);
        if (next < plucks.size()) {
            count = std::min(count, plucks[next].sample - done);
        }
        bank.render(samples.data() + done, count);
        done += count;
    }

    std::FILE* file = std::fopen(argv[2], "wb");
    if (file == nullptr) {
        std::perror("open");
        return 1;
    }
    std::fwrite(samples.data(), sizeof(int32_t), samples.size(), file);
    std::fclose(file);
    return 0;
}
