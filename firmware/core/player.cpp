#include "core/player.h"

namespace {

// Steps per beat for each mode.
constexpr int STRUM_STEPS_PER_BEAT = 2;
constexpr int ARP_STEPS_PER_BEAT = 1;

// Semitones below the chord note a hammer on starts, and above it a pull off starts.
constexpr int LEGATO_INTERVAL = 2;

// Arp steps between plucking a hammer on or pull off and reaching the chord note,
// as one over this number.
constexpr int LEGATO_DIVISOR = 2;

// Seconds between strings within a strum. It stays the same at every tempo.
constexpr double STRUM_GAP = 0.012;

// Strength of strings strummed and of strings plucked together.
constexpr int32_t STRUM_VELOCITY = to_q15(0.8f);
constexpr int32_t PLUCK_VELOCITY = Q15_ONE;

// Picks per beat when tremolo picking a note, and the strength of down and up picks.
constexpr int TREMOLO_PICKS_PER_BEAT = 4;
constexpr int32_t TREMOLO_DOWN_VELOCITY = to_q15(0.8f);
constexpr int32_t TREMOLO_UP_VELOCITY = to_q15(0.6f);

int smaller(int a, int b) {
    return a < b ? a : b;
}

int32_t scaled(int32_t velocity, int32_t level) {
    return static_cast<int32_t>((static_cast<int64_t>(velocity) * level) >> 15);
}

// Returns the string to pluck for a string in a step played together, or -1 if it
// is silent. A muted string below the chord's bass plays the bass string instead,
// so a pattern that starts on the low strings still finds the root of every chord.
int together_string(int string, const Shape& shape) {
    if (shape[string] != MUTED) {
        return string;
    }
    const int bass = bass_string(shape);
    return string < bass ? bass : -1;
}

}  // namespace

void Player::init(double bpm, int32_t lead_level, int32_t output_level) {
    head_.store(0);
    tail_.store(0);
    mode_ = audio_mode_ = Mode::Strum;
    bpm_ = bpm < MIN_BPM ? MIN_BPM : (bpm > MAX_BPM ? MAX_BPM : bpm);
    timing_ = timing_for(bpm_);
    lead_level_ = lead_level;
    output_level_ = output_level;
    strum_gap_ = static_cast<int>(STRUM_GAP * bank_.sample_rate());
    playing_ = has_chord_ = started_ = strumming_ = false;
    tremolo_midi_ = tremolo_note_ = NO_NOTE;
    cancel_legato();
}

Player::Timing Player::timing_for(double bpm) const {
    const double beat = bank_.sample_rate() * 60.0 / bpm;
    return timing_from(static_cast<int>(beat / ARP_STEPS_PER_BEAT));
}

Player::Timing Player::timing_from(int arp_samples) {
    const int beat = arp_samples * ARP_STEPS_PER_BEAT;
    return {beat / STRUM_STEPS_PER_BEAT, arp_samples, arp_samples / LEGATO_DIVISOR, beat / TREMOLO_PICKS_PER_BEAT};
}

// Returns the slot to write the next command into, or nullptr if the queue is full.
Player::Command* Player::next_free() {
    const uint32_t head = head_.load(std::memory_order_relaxed);
    if ((head + 1) % QUEUE_SIZE == tail_.load(std::memory_order_acquire)) {
        return nullptr;
    }
    return &queue_[head];
}

// Hands the slot from next_free to the audio side.
void Player::send() {
    const uint32_t head = head_.load(std::memory_order_relaxed);
    head_.store((head + 1) % QUEUE_SIZE, std::memory_order_release);
}

bool Player::send_kind(Kind kind) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = kind;
    send();
    return true;
}

bool Player::set_mode(Mode mode) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::Mode;
    command->mode = mode;
    send();
    mode_ = mode;
    return true;
}

bool Player::play(const Shape& shape, const Pattern& arp, const Pattern& strum) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::Play;
    command->chord = {shape, arp, strum};
    send();
    playing_ = true;
    return true;
}

bool Player::stop() {
    if (!send_kind(Kind::Stop)) {
        return false;
    }
    playing_ = false;
    tremolo_midi_ = NO_NOTE;
    return true;
}

bool Player::set_tempo(double bpm) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    bpm = bpm < MIN_BPM ? MIN_BPM : (bpm > MAX_BPM ? MAX_BPM : bpm);
    command->kind = Kind::Timing;
    command->timing = timing_for(bpm);
    send();
    bpm_ = bpm;
    return true;
}

bool Player::play_note(int midi) {
    // A velocity below zero stands for the lead level, which the audio side holds.
    return pluck(place_note(midi), midi, -1);
}

bool Player::pluck(int string, int midi, int32_t velocity) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::Pluck;
    command->string = string;
    command->midi = midi;
    command->value = velocity;
    send();
    return true;
}

bool Player::play_step(const Shape& shape, const Step& step) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::Step;
    command->chord.shape = shape;
    command->step = step;
    send();
    return true;
}

bool Player::start_tremolo(int midi) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::Tremolo;
    command->string = place_note(midi);
    command->midi = midi;
    send();
    tremolo_midi_ = midi;
    return true;
}

bool Player::stop_tremolo() {
    if (!send_kind(Kind::StopTremolo)) {
        return false;
    }
    tremolo_midi_ = NO_NOTE;
    return true;
}

bool Player::set_lead_level(int32_t q15) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::LeadLevel;
    command->value = q15;
    send();
    return true;
}

bool Player::set_strum_gap(int samples) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::StrumGap;
    command->value = samples > 1 ? samples : 1;
    send();
    return true;
}

bool Player::set_output_level(int32_t q15) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::OutputLevel;
    command->value = q15;
    send();
    return true;
}

bool Player::set_string(StringSetting setting, int32_t value) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::String;
    command->setting = setting;
    command->value = value;
    send();
    return true;
}

bool Player::set_loop_state(int32_t state) {
    Command* command = next_free();
    if (command == nullptr) {
        return false;
    }
    command->kind = Kind::Loop;
    command->value = state;
    send();
    return true;
}

void Player::reset() {
    has_chord_ = started_ = strumming_ = false;
    tremolo_note_ = NO_NOTE;
    cancel_legato();
}

void Player::follow_sound(const Player& other) {
    lead_level_ = other.lead_level_;
    strum_gap_ = other.strum_gap_;
    bank_.set_sustain(other.bank_.sustain());
    bank_.set_brightness(other.bank_.brightness());
    bank_.set_damping(other.bank_.damping());
    bank_.set_position(other.bank_.position());
}

void Player::snapshot(Listener& listener, Command& command) const {
    command.kind = Kind::Mode;
    command.mode = audio_mode_;
    listener.heard(command);
    command.kind = Kind::Timing;
    command.timing = timing_;
    listener.heard(command);
    if (has_chord_) {
        command.kind = Kind::Play;
        command.chord = current_;
        listener.heard(command);
    }
    if (tremolo_note_ != NO_NOTE) {
        command.kind = Kind::Tremolo;
        command.string = tremolo_string_;
        command.midi = tremolo_note_;
        listener.heard(command);
    }
}

void Player::apply_string(StringSetting setting, int32_t value) {
    switch (setting) {
        case StringSetting::Sustain:
            bank_.set_sustain(static_cast<float>(value) / 1000.0f);
            break;
        case StringSetting::Brightness:
            bank_.set_brightness(value);
            break;
        case StringSetting::Damping:
            bank_.set_damping(value);
            break;
        case StringSetting::Position:
            bank_.set_position(value);
            break;
    }
}

void Player::receive() {
    uint32_t tail = tail_.load(std::memory_order_relaxed);
    while (tail != head_.load(std::memory_order_acquire)) {
        apply(queue_[tail]);
        tail = (tail + 1) % QUEUE_SIZE;
        tail_.store(tail, std::memory_order_release);
    }
}

void Player::apply(const Command& command) {
    switch (command.kind) {
        case Kind::Mode:
            audio_mode_ = command.mode;
            break;
        case Kind::Play:
            current_ = command.chord;
            has_chord_ = true;
            break;
        case Kind::Stop:
            has_chord_ = false;
            tremolo_note_ = NO_NOTE;
            break;
        case Kind::Timing:
            timing_ = command.timing;
            break;
        case Kind::Pluck:
            bank_.pluck(command.string, command.midi, command.value < 0 ? lead_level_ : command.value);
            break;
        case Kind::Step:
            start_step(command.chord.shape, command.step);
            break;
        case Kind::Tremolo:
            tremolo_string_ = command.string;
            tremolo_note_ = command.midi;
            tremolo_wait_ = 0;
            tremolo_up_ = false;
            break;
        case Kind::StopTremolo:
            tremolo_note_ = NO_NOTE;
            break;
        case Kind::LeadLevel:
            lead_level_ = command.value;
            break;
        case Kind::StrumGap:
            strum_gap_ = command.value;
            break;
        case Kind::OutputLevel:
            output_level_ = command.value;
            break;
        case Kind::String:
            apply_string(command.setting, command.value);
            break;
        case Kind::Loop:
            break;
    }
    if (listener_ != nullptr) {
        listener_->heard(command);
    }
}

void Player::render(int32_t* out, int count) {
    receive();

    int pos = 0;
    while (pos < count) {
        const bool patterned = audio_mode_ != Mode::Note && has_chord_;
        if (!patterned) {
            started_ = false;
        } else if (!started_ || audio_mode_ != started_mode_ || current_.shape != started_shape_) {
            started_ = true;
            started_mode_ = audio_mode_;
            started_shape_ = current_.shape;
            step_ = 0;
            countdown_ = 0;
            strumming_ = false;
            cancel_legato();
        }
        const bool tremolo = audio_mode_ == Mode::Note && tremolo_note_ != NO_NOTE;
        if (!tremolo) {
            // The next note to tremolo starts at once, with a down pick.
            tremolo_wait_ = 0;
            tremolo_up_ = false;
        }

        if (patterned && countdown_ == 0) {
            start_pattern_step();
            countdown_ = audio_mode_ == Mode::Strum ? timing_.strum : timing_.arp;
        }
        if (strumming_ && strum_wait_ == 0) {
            continue_strum();
        }
        if (legato_wait_ == 0) {
            finish_legato();
        }
        if (tremolo && tremolo_wait_ == 0) {
            pick_tremolo();
        }

        // Render up to the next thing that falls due.
        int chunk = count - pos;
        if (patterned) {
            chunk = smaller(chunk, countdown_);
        }
        const bool strumming = strumming_;
        if (strumming) {
            chunk = smaller(chunk, strum_wait_);
        }
        const bool legato = legato_wait_ > 0;
        if (legato) {
            chunk = smaller(chunk, legato_wait_);
        }
        if (tremolo) {
            chunk = smaller(chunk, tremolo_wait_);
        }
        bank_.render(out + pos, chunk);
        pos += chunk;
        if (patterned) {
            countdown_ -= chunk;
        }
        if (strumming) {
            strum_wait_ -= chunk;
        }
        if (legato) {
            legato_wait_ -= chunk;
        }
        if (tremolo) {
            tremolo_wait_ -= chunk;
        }
    }
}

void Player::pick_tremolo() {
    const int32_t velocity = tremolo_up_ ? TREMOLO_UP_VELOCITY : TREMOLO_DOWN_VELOCITY;
    bank_.pluck(tremolo_string_, tremolo_note_, scaled(velocity, lead_level_));
    tremolo_up_ = !tremolo_up_;
    tremolo_wait_ = timing_.tremolo;
}

void Player::start_pattern_step() {
    const Pattern& pattern = audio_mode_ == Mode::Strum ? current_.strum : current_.arp;
    start_step(current_.shape, pattern.steps[step_ % pattern.length]);
    step_ = (step_ + 1) % pattern.length;
}

void Player::start_step(const Shape& chord, const Step& step) {
    if (is_rest(step)) {
        return;
    }
    if (step.roll != Roll::Together) {
        start_strum(chord, step);
        return;
    }
    for (int index = 0; index < NUM_STRINGS; ++index) {
        if (step.strings[index] == Articulation::None) {
            continue;
        }
        const int string = together_string(index, chord);
        if (string >= 0) {
            sound_string(string, string_note(chord, string), step.strings[index], PLUCK_VELOCITY);
        }
    }
}

void Player::sound_string(int string, int midi, Articulation articulation, int32_t velocity) {
    if (articulation == Articulation::Pluck) {
        bank_.pluck(string, midi, velocity);
        return;
    }
    // Pluck a nearby note, then move to the chord note part way through the step
    // without plucking again.
    const int start = articulation == Articulation::Hammer ? midi - LEGATO_INTERVAL : midi + LEGATO_INTERVAL;
    bank_.pluck(string, start, velocity);
    legato_midi_[string] = midi;
    legato_wait_ = timing_.legato;
}

void Player::finish_legato() {
    for (int string = 0; string < NUM_STRINGS; ++string) {
        if (legato_midi_[string] != NO_NOTE) {
            bank_.slide(string, legato_midi_[string]);
            legato_midi_[string] = NO_NOTE;
        }
    }
}

void Player::cancel_legato() {
    for (int& midi : legato_midi_) {
        midi = NO_NOTE;
    }
    legato_wait_ = 0;
}

void Player::start_strum(const Shape& chord, const Step& step) {
    // Muted strings are damped so they do not ring under the chord.
    for (int string = 0; string < NUM_STRINGS; ++string) {
        if (chord[string] == MUTED) {
            bank_.damp(string);
        }
    }
    // A down strum runs from the low E towards the high E, and an up strum runs back.
    strum_chord_ = chord;
    strum_articulations_ = step;
    strum_direction_ = step.roll == Roll::Down ? 1 : -1;
    strum_next_ = next_strum_string(step.roll == Roll::Down ? 0 : NUM_STRINGS - 1);
    strumming_ = strum_next_ >= 0 && strum_next_ < NUM_STRINGS;
    strum_wait_ = 0;
}

// Returns the first string from this one in the strum's direction that it hits,
// or a string off the end of the neck if there are no more.
int Player::next_strum_string(int string) const {
    while (string >= 0 && string < NUM_STRINGS &&
           (strum_chord_[string] == MUTED || strum_articulations_.strings[string] == Articulation::None)) {
        string += strum_direction_;
    }
    return string;
}

// Plays the next string and waits one gap before the one after it.
void Player::continue_strum() {
    const int string = strum_next_;
    sound_string(string, string_note(strum_chord_, string), strum_articulations_.strings[string], STRUM_VELOCITY);
    strum_next_ = next_strum_string(string + strum_direction_);
    strumming_ = strum_next_ >= 0 && strum_next_ < NUM_STRINGS;
    strum_wait_ = strum_gap_;
}
