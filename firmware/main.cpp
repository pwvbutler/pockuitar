// Firmware entry point. Reads keys from the switches and over USB serial and
// hands them to the controller, showing what it reports on serial and its screen
// on the OLED if one is connected. The second core runs the live player and the looper's, each
// with its own string bank, and sends the sound to an I2S DAC.
//
// Saved settings are loaded at power on. Holding shift at power on erases them
// and starts with the built in settings.
//
// The controller describes what the keys do. A question mark prints the tempo,
// how busy the audio core is and the sample rate being played.

#include <cstdio>

#include <atomic>

#include "hardware/clocks.h"
#include "hardware/i2c.h"
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#include "core/chords.h"
#include "core/controller.h"
#include "core/keys.h"
#include "core/looper.h"
#include "core/patterns.h"
#include "core/player.h"
#include "core/screen.h"
#include "core/soft_clip.h"
#include "core/string_bank.h"
#include "hw/i2s.h"
#include "hw/oled.h"
#include "hw/storage.h"
#include "hw/switches.h"

namespace {

constexpr uint PIN_SDA = 4;
constexpr uint PIN_SCL = 5;
constexpr uint I2C_HZ = 400000;

// Set to Layout::Numpad to type on a numpad.
constexpr Layout LAYOUT = Layout::Laptop;

// Set to Wiring::Direct for switches that each have their own pin.
constexpr Wiring WIRING = Wiring::Matrix;

// The DAC's bit clock pin is followed by its word clock pin.
constexpr uint PIN_DIN = 26;
constexpr uint PIN_BCK = 27;

// A multiple of 64 times the sample rate, so the DAC runs at exactly that rate.
constexpr uint32_t SYSTEM_KHZ = 153600;
constexpr int SAMPLE_RATE = 48000;
constexpr double START_BPM = 90.0;
// Time for a switch held at power on to be read.
constexpr uint32_t BOOT_KEYS_MS = 20;

ChordBook book;
PatternBook arps = arp_book();
PatternBook strums = strum_book();
StringBank bank;
Player player(bank);
StringBank loop_bank;
Player loop_player(loop_bank);
Looper looper(player, loop_player);
SoftClip clipper;
I2sOut i2s;
Switches switches;

// Prints a message from the controller.
void show(const char* text) {
    std::printf("%s\n", text);
}

Controller controller(player, book, arps, strums, looper, show);

// Written by the audio core: the share of the last second spent rendering, in
// tenths of a percent, the same for the slowest block, the count of blocks that
// finished late, and the frames per second the DAC took.
std::atomic<uint32_t> load_average{0};
std::atomic<uint32_t> load_worst{0};
std::atomic<uint32_t> late_blocks{0};
std::atomic<uint32_t> played_rate{0};

// Set by the first core to have the audio core go silent, and by the audio core
// once both of its buffers are.
std::atomic<bool> mute_wanted{false};
std::atomic<bool> muted{false};

Oled oled;
bool oled_ready = false;

static_assert(SCREEN_COLUMNS == OLED_COLUMNS, "the controller lays out text for the OLED's width");

void draw() {
    if (!oled_ready) {
        return;
    }
    Screen screen;
    controller.draw(screen);
    oled.clear();
    for (int row = 0; row < SCREEN_ROWS; ++row) {
        oled.text(row, 0, screen.line[row]);
    }
    oled.flush();
}

// Waits until the audio core is playing silence, or lets it play again.
void set_muted(bool on) {
    mute_wanted.store(on);
    while (muted.load() != on) {
        tight_loop_contents();
    }
}

// Writes settings to flash. The sound drops out while it is written.
bool store_settings(const uint8_t* data, std::size_t size) {
    set_muted(true);
    const bool written = storage_write(data, size);
    set_muted(false);
    return written;
}

// Reads the switches once they have settled, taking any presses, and returns
// true if shift is held.
bool shift_held() {
    sleep_ms(BOOT_KEYS_MS);
    bool held = false;
    KeyEvent event;
    while (switches.next(&event)) {
        held = held || (event.down && action_for_key(event.key).action == Action::Shift);
    }
    return held;
}

// Acts on a key press from either source. The LED changes with each one.
void press_key(const KeyPress& press) {
    static bool lit = false;
    if (press.action == Action::None) {
        return;
    }
    lit = !lit;
    gpio_put(PICO_DEFAULT_LED_PIN, lit);
    controller.handle(press);
    draw();
}

void print_help() {
    if (LAYOUT == Layout::Laptop) {
        std::printf("1-9 chords or notes  a=arp  s=strum  d=note  c=chord page\n"
                    "z=shift  x=loop, z x stops or erases  ]=up  [=down  enter=stop, or back from chord page  space=stop  ?=status\n"
                    "z enter on the play page saves the settings\n"
                    "chord edit: 4 6 string  8 2 fret  5 strum  x=mute  z x=reset\n"
                    "z c=sound page  d in note mode=scale page  z and 1-9=edit scale\n"
                    "s in strum mode or a in arp mode=pattern page\n"
                    "step edit: 1-6 strings  ] [=strum  enter=next  z 4 z 6=move  x=rest  z x=delete\n"
                    "           8 listen  9 chords  z enter=save  space=discard\n"
                    "scale edit: 4 6 move  8 2 semitone  x=built in  z enter=save  space=discard\n");
    } else {
        std::printf("1-9 chords or notes  /=arp  *=strum  backspace=note  tab=chord page\n"
                    "0=shift  .=loop, 0 . stops or erases  -=up  +=down  enter=stop, or back from chord page  space=stop  ?=status\n"
                    "0 enter on the play page saves the settings\n"
                    "chord edit: 4 6 string  8 2 fret  5 strum  .=mute  0 .=reset\n"
                    "0 tab=sound page  backspace in note mode=scale page  0 and 1-9=edit scale\n"
                    "* in strum mode or / in arp mode=pattern page\n"
                    "step edit: 1-6 strings  - +=strum  enter=next  0 4 0 6=move  .=rest  0 .=delete\n"
                    "           8 listen  9 chords  0 enter=save  space=discard\n"
                    "scale edit: 4 6 move  8 2 semitone  .=built in  0 enter=save  space=discard\n");
    }
}

void print_status() {
    const uint32_t average = load_average.load();
    const uint32_t worst = load_worst.load();
    std::printf("tempo %.1f  audio core %lu.%lu%%  worst block %lu.%lu%%  late blocks %lu  rate %lu Hz\n", player.bpm(),
                static_cast<unsigned long>(average / 10), static_cast<unsigned long>(average % 10),
                static_cast<unsigned long>(worst / 10), static_cast<unsigned long>(worst % 10),
                static_cast<unsigned long>(late_blocks.load()), static_cast<unsigned long>(played_rate.load()));
}

// Scales a block from full level to silence, or from silence to full level.
void fade(uint32_t* out, int32_t* mix, bool in) {
    for (int i = 0; i < I2S_BLOCK; ++i) {
        const int32_t gain = in ? i : I2S_BLOCK - 1 - i;
        out[i] = i2s_frame(clipper.process(mix[i]) * gain / I2S_BLOCK);
    }
}

// Runs on the second core. Fills each buffer as the DAC frees it.
void audio_loop() {
    static int32_t mix[I2S_BLOCK];
    static int32_t loop_mix[I2S_BLOCK];
    constexpr uint32_t BLOCK_US = 1000000ull * I2S_BLOCK / SAMPLE_RATE;
    constexpr int BLOCKS_PER_REPORT = SAMPLE_RATE / I2S_BLOCK;

    // Lets the first core pause this one while it writes to flash.
    flash_safe_execute_core_init();
    i2s.start();
    int silent_blocks = 0;
    uint64_t report_start = time_us_64();
    uint64_t busy = 0;
    uint32_t slowest = 0;
    int blocks = 0;
    while (true) {
        uint32_t* out = i2s.wait();
        const bool mute = mute_wanted.load();
        // Once the sound has faded out, hold the players and play silence.
        if (mute && silent_blocks > 0) {
            for (int i = 0; i < I2S_BLOCK; ++i) {
                out[i] = 0;
            }
            // The second silent block leaves both buffers silent.
            if (++silent_blocks > 2) {
                silent_blocks = 3;
                muted.store(true);
            }
            continue;
        }
        const uint64_t begin = time_us_64();
        player.render(mix, I2S_BLOCK);
        looper.render(loop_mix, I2S_BLOCK);
        clipper.set_level(player.output_level());
        for (int i = 0; i < I2S_BLOCK; ++i) {
            mix[i] += loop_mix[i];
        }
        if (mute) {
            fade(out, mix, false);
            silent_blocks = 1;
        } else if (silent_blocks > 0) {
            fade(out, mix, true);
            silent_blocks = 0;
            muted.store(false);
        } else {
            for (int i = 0; i < I2S_BLOCK; ++i) {
                out[i] = i2s_frame(clipper.process(mix[i]));
            }
        }
        const uint64_t end = time_us_64();
        if (i2s.late()) {
            late_blocks.store(late_blocks.load() + 1);
        }

        const uint32_t took = static_cast<uint32_t>(end - begin);
        busy += took;
        slowest = took > slowest ? took : slowest;
        if (++blocks == BLOCKS_PER_REPORT) {
            load_average.store(static_cast<uint32_t>(1000 * busy / (static_cast<uint64_t>(blocks) * BLOCK_US)));
            load_worst.store(1000 * slowest / BLOCK_US);
            played_rate.store(static_cast<uint32_t>(1000000ull * blocks * I2S_BLOCK / (end - report_start)));
            report_start = end;
            busy = 0;
            slowest = 0;
            blocks = 0;
        }
    }
}

}  // namespace

int main() {
    set_sys_clock_khz(SYSTEM_KHZ, true);
    stdio_init_all();

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    i2c_init(i2c0, I2C_HZ);
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
    const uint8_t address = Oled::find(i2c0);
    oled_ready = address != 0 && oled.init(i2c0, address);

    bank.init(SAMPLE_RATE);
    player.init(START_BPM, DEFAULT_LEAD_LEVEL, DEFAULT_OUTPUT_LEVEL);
    loop_bank.init(SAMPLE_RATE);
    loop_player.init(START_BPM, DEFAULT_LEAD_LEVEL);
    clipper.init(static_cast<float>(DEFAULT_OUTPUT_LEVEL) / Q15_ONE);
    i2s.init(PIN_DIN, PIN_BCK, SAMPLE_RATE);

    switches.init(WIRING);
    const bool reset = shift_held();
    if (!reset) {
        std::size_t size = 0;
        const uint8_t* saved = storage_read(&size);
        if (saved != nullptr) {
            controller.load_settings(saved, size);
        }
    }
    multicore_launch_core1(audio_loop);
    controller.set_store(store_settings);
    if (reset) {
        // The audio core has to be running before flash can be erased.
        set_muted(true);
        const bool erased = storage_erase();
        set_muted(false);
        controller.notice(erased ? "settings reset" : "reset failed");
    }
    draw();

    bool connected = false;
    while (true) {
        // Anything printed before a terminal opens is lost, so greet each one.
        const bool now = stdio_usb_connected();
        if (now && !connected) {
            print_help();
        }
        connected = now;

        // Releasing a key does nothing.
        KeyEvent event;
        while (switches.next(&event)) {
            if (event.down) {
                press_key(action_for_key(event.key));
            }
        }

        // Waiting briefly for serial input keeps the switches responsive.
        const int c = getchar_timeout_us(1000);
        if (c == PICO_ERROR_TIMEOUT) {
            continue;
        }
        if (c == '?') {
            print_status();
            continue;
        }
        press_key(action_for(LAYOUT, c));
    }
}
