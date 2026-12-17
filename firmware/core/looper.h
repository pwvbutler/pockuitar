// A one button looper that records the commands the player carries out and
// replays them.
//
// A loop is a list of player commands, such as playing a chord or plucking a
// note, each with the number of samples from the start of the loop. The loop is
// replayed on a player and string bank of its own, so live playing carries on
// over it without taking its strings. It is heard with the current sound
// settings, and keeps the chords, patterns and tempo it was recorded with.
//
// Tapping goes from empty to recording, then closes the loop and plays it, then
// stops and plays it again in turn. Holding stops playback, and erases the loop
// when it is stopped or still recording.
//
// tap and hold are called from the thread or core that controls the live player.
// They send the new state through the player's queue, so it takes effect in
// order with the commands around it. Recording and render run on the audio side.
//
// Commands are packed into a fixed list, and the patterns they use are kept once
// each in a table. Commands that do not fit are left out. A looper holds about
// 20 KB, so make it static or global. This file has no hardware dependencies.

#pragma once

#include <atomic>
#include <cstdint>

#include "core/player.h"

enum class LoopState : uint8_t { Empty, Recording, Playing, Stopped };

class Looper final : public Player::Listener {
public:
    // Most commands and different patterns a loop can hold.
    static constexpr int MAX_COMMANDS = 1024;
    static constexpr int MAX_PATTERNS = 32;

    // Records the commands of the live player and replays them on the loop
    // player, which needs a string bank of its own.
    Looper(Player& live, Player& loop) : live_(live), loop_(loop) { live_.set_listener(this); }

    // The live player refers back to the looper, so it cannot be copied.
    Looper(const Looper&) = delete;
    Looper& operator=(const Looper&) = delete;

    // Control side.

    // The state the looper is in or about to move to.
    LoopState state() const { return requested_; }
    // Moves to the next state in the tap cycle. Returns false, and changes
    // nothing, if the player's queue is full.
    bool tap();
    // Stops playback, or erases the loop. Returns false if there is nothing to do
    // or the queue is full.
    bool hold();
    // The length of the closed loop in seconds.
    double seconds() const;
    // Whether commands were left out of the current recording.
    bool full() const { return full_.load(); }

    // Audio side.

    // Takes a command from the live player.
    void heard(const Player::Command& command) override;
    // Overwrites out with the next count samples of the loop. Call after the live
    // player has rendered the same samples.
    void render(int32_t* out, int count);

private:
    // A recorded command. Only the member its kind uses is set.
    struct Entry {
        uint32_t time;
        Player::Kind kind;
        union {
            Mode mode;
            struct {
                Shape shape;
                uint8_t arp;
                uint8_t strum;
            } play;
            struct {
                Shape shape;
                uint16_t step;
            } step;
            struct {
                uint8_t string;
                uint8_t midi;
                int32_t velocity;
            } note;
            int32_t arp_samples;
        };
    };

    bool request(LoopState state);
    void change(LoopState state);
    void rewind();
    void store(const Player::Command& command);
    // The table index of a pattern, adding it if needed, or -1 if the table is full.
    int pattern_index(const Pattern& pattern);
    void replay(const Entry& entry);

    Player& live_;
    Player& loop_;

    // Control side state.
    LoopState requested_ = LoopState::Empty;

    // Written by the audio side for the control side. The control side also
    // clears full_ before a recording starts.
    std::atomic<uint32_t> length_{0};
    std::atomic<bool> full_{false};

    // Audio side state.
    LoopState state_ = LoopState::Empty;
    Entry entries_[MAX_COMMANDS] = {};
    Pattern patterns_[MAX_PATTERNS] = {};
    int size_ = 0;
    int pattern_count_ = 0;
    uint32_t pos_ = 0;
    // Index of the next command to replay.
    int index_ = 0;
    // Scratch for building commands, which are too large to keep on the stack.
    Player::Command command_ = {};
};
