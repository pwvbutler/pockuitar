#include "core/looper.h"

namespace {

// Shortest loop as a fraction of a second, so two quick taps do not restart it
// many times a block.
constexpr int MIN_LENGTH_DIVISOR = 10;

// Bits for the roll and for each string's articulation in a packed step.
constexpr int FIELD_BITS = 2;
constexpr int FIELD_MASK = (1 << FIELD_BITS) - 1;

uint16_t pack_step(const Step& step) {
    int packed = static_cast<int>(step.roll);
    for (int s = 0; s < NUM_STRINGS; ++s) {
        packed |= static_cast<int>(step.strings[s]) << (FIELD_BITS * (s + 1));
    }
    return static_cast<uint16_t>(packed);
}

Step unpack_step(uint16_t packed) {
    Step step;
    step.roll = static_cast<Roll>(packed & FIELD_MASK);
    for (int s = 0; s < NUM_STRINGS; ++s) {
        step.strings[s] = static_cast<Articulation>((packed >> (FIELD_BITS * (s + 1))) & FIELD_MASK);
    }
    return step;
}

bool same_pattern(const Pattern& a, const Pattern& b) {
    if (a.length != b.length) {
        return false;
    }
    for (int i = 0; i < a.length; ++i) {
        if (pack_step(a.steps[i]) != pack_step(b.steps[i])) {
            return false;
        }
    }
    return true;
}

}  // namespace

bool Looper::tap() {
    switch (requested_) {
        case LoopState::Empty:
            full_.store(false);
            return request(LoopState::Recording);
        case LoopState::Recording:
            return request(LoopState::Playing);
        case LoopState::Playing:
            return request(LoopState::Stopped);
        case LoopState::Stopped:
            return request(LoopState::Playing);
    }
    return false;
}

bool Looper::hold() {
    switch (requested_) {
        case LoopState::Recording:
            return request(LoopState::Empty);
        case LoopState::Playing:
            return request(LoopState::Stopped);
        case LoopState::Stopped:
            return request(LoopState::Empty);
        case LoopState::Empty:
            break;
    }
    return false;
}

double Looper::seconds() const {
    return static_cast<double>(length_.load()) / live_.sample_rate();
}

bool Looper::request(LoopState state) {
    if (!live_.set_loop_state(static_cast<int32_t>(state))) {
        return false;
    }
    requested_ = state;
    return true;
}

void Looper::heard(const Player::Command& command) {
    if (command.kind == Player::Kind::Loop) {
        change(static_cast<LoopState>(command.value));
    } else if (state_ == LoopState::Recording) {
        store(command);
    }
}

void Looper::change(LoopState state) {
    const LoopState before = state_;
    state_ = state;
    if (state == LoopState::Recording) {
        size_ = 0;
        pattern_count_ = 0;
        pos_ = 0;
        length_.store(0);
        live_.snapshot(*this, command_);
    } else if (state == LoopState::Playing) {
        if (before == LoopState::Recording) {
            const uint32_t shortest = live_.sample_rate() / MIN_LENGTH_DIVISOR;
            length_.store(pos_ > shortest ? pos_ : shortest);
        }
        rewind();
    } else {
        loop_.stop();
    }
}

void Looper::rewind() {
    pos_ = 0;
    index_ = 0;
    loop_.reset();
}

int Looper::pattern_index(const Pattern& pattern) {
    for (int i = 0; i < pattern_count_; ++i) {
        if (same_pattern(patterns_[i], pattern)) {
            return i;
        }
    }
    if (pattern_count_ == MAX_PATTERNS) {
        return -1;
    }
    patterns_[pattern_count_] = pattern;
    return pattern_count_++;
}

void Looper::store(const Player::Command& command) {
    Entry entry = {};
    entry.time = pos_;
    entry.kind = command.kind;
    switch (command.kind) {
        case Player::Kind::Mode:
            entry.mode = command.mode;
            break;
        case Player::Kind::Play: {
            const int arp = pattern_index(command.chord.arp);
            const int strum = pattern_index(command.chord.strum);
            if (arp < 0 || strum < 0) {
                full_.store(true);
                return;
            }
            entry.play = {command.chord.shape, static_cast<uint8_t>(arp), static_cast<uint8_t>(strum)};
            break;
        }
        case Player::Kind::Step:
            entry.step = {command.chord.shape, pack_step(command.step)};
            break;
        case Player::Kind::Pluck:
        case Player::Kind::Tremolo:
            entry.note = {static_cast<uint8_t>(command.string), static_cast<uint8_t>(command.midi), command.value};
            break;
        case Player::Kind::Timing:
            entry.arp_samples = command.timing.arp;
            break;
        case Player::Kind::Stop:
        case Player::Kind::StopTremolo:
            break;
        default:
            // Sound settings follow the live player, so they are not recorded.
            return;
    }
    if (size_ == MAX_COMMANDS) {
        full_.store(true);
        return;
    }
    entries_[size_++] = entry;
}

void Looper::replay(const Entry& entry) {
    command_.kind = entry.kind;
    switch (entry.kind) {
        case Player::Kind::Mode:
            command_.mode = entry.mode;
            break;
        case Player::Kind::Play:
            command_.chord = {entry.play.shape, patterns_[entry.play.arp], patterns_[entry.play.strum]};
            break;
        case Player::Kind::Step:
            command_.chord.shape = entry.step.shape;
            command_.step = unpack_step(entry.step.step);
            break;
        case Player::Kind::Pluck:
        case Player::Kind::Tremolo:
            command_.string = entry.note.string;
            command_.midi = entry.note.midi;
            command_.value = entry.note.velocity;
            break;
        case Player::Kind::Timing:
            command_.timing = Player::timing_from(entry.arp_samples);
            break;
        default:
            break;
    }
    loop_.apply(command_);
}

void Looper::render(int32_t* out, int count) {
    loop_.follow_sound(live_);

    if (state_ != LoopState::Playing) {
        if (state_ == LoopState::Recording) {
            pos_ += count;
        }
        // Let the loop's strings ring out.
        loop_.render(out, count);
        return;
    }

    // Render in pieces that end where the next command or the end of the loop falls.
    const uint32_t length = length_.load(std::memory_order_relaxed);
    int done = 0;
    while (done < count) {
        while (index_ < size_ && entries_[index_].time <= pos_) {
            replay(entries_[index_++]);
        }
        const uint32_t end = index_ < size_ ? entries_[index_].time : length;
        const uint32_t left = static_cast<uint32_t>(count - done);
        const int chunk = static_cast<int>(end - pos_ < left ? end - pos_ : left);
        loop_.render(out + done, chunk);
        pos_ += chunk;
        done += chunk;
        if (pos_ >= length) {
            rewind();
        }
    }
}
