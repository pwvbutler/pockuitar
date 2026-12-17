// Plays a chord as a strum or an arpeggio, or single notes, timed by counting
// rendered samples.
//
// The control methods are called from one thread or core and render from
// another. A control method puts a command in a queue and render carries it out
// at the start of its next block, so neither side waits for the other. A control
// method returns false, and changes nothing, if the queue is full.
//
// A new mode or chord restarts the pattern at once from its first step, and a
// new arpeggio pattern for the same chord takes effect from the next step.
// Strings are left ringing when playing stops.
//
// play_note, pluck and play_step make single sounds outside the pattern, for
// note mode and for hearing chords and patterns while they are edited.
//
// A step played together plucks its strings at once, with muted low strings
// moved to the bass string. A strummed step plays the strings it uses that sound
// in the chord, one after another, leaves the others ringing, and damps the
// strings the chord mutes.
//
// start_tremolo repicks one note in time with the tempo, alternating down and up
// picks, until stop_tremolo or stop. It only sounds in note mode.
//
// A tempo change lets each step or tremolo pick already under way finish at the
// old tempo.
//
// A listener, if set, is given each command on the audio side as it is carried
// out, so that commands can be recorded. apply, reset and follow_sound let the
// audio side drive a second player with them. This file has no hardware
// dependencies.

#pragma once

#include <atomic>
#include <cstdint>

#include "core/chords.h"
#include "core/patterns.h"
#include "core/string_bank.h"

enum class Mode : uint8_t { Strum, Arp, Note };

// String bank settings. Sustain is in milliseconds, and the others are Q15 as
// the string bank takes them.
enum class StringSetting : uint8_t { Sustain, Brightness, Damping, Position };

// Range of tempos in beats per minute.
constexpr double MIN_BPM = 40.0;
constexpr double MAX_BPM = 240.0;

class Player {
public:
    enum class Kind : uint8_t {
        Mode,
        Play,
        Stop,
        Timing,
        Pluck,
        Step,
        Tremolo,
        StopTremolo,
        LeadLevel,
        StrumGap,
        OutputLevel,
        String,
        Loop,
    };

    struct Chord {
        Shape shape;
        Pattern arp;
        Pattern strum;
    };

    // Samples per strum step, per arp step, before a hammer on or pull off
    // reaches its note, and per tremolo pick.
    struct Timing {
        int strum;
        int arp;
        int legato;
        int tremolo;
    };

    // Only the fields its kind uses are set.
    struct Command {
        Kind kind;
        Mode mode;
        Chord chord;
        Step step;
        Timing timing;
        StringSetting setting;
        int string;
        int midi;
        int32_t value;
    };

    // Is given each command as the audio side carries it out.
    class Listener {
    public:
        virtual void heard(const Command& command) = 0;

    protected:
        // Listeners are never deleted through this class.
        ~Listener() = default;
    };

    // The timing of a tempo with this many samples per arp step.
    static Timing timing_from(int arp_samples);

    explicit Player(StringBank& bank) : bank_(bank) {}

    // Sets the tempo and the starting state. Call after the bank is set up and
    // before render runs.
    void init(double bpm, int32_t lead_level = Q15_ONE, int32_t output_level = Q15_ONE);
    // Call before render runs.
    void set_listener(Listener* listener) { listener_ = listener; }

    // Control side.

    bool set_mode(Mode mode);
    // Plays a chord in the current mode with the pattern for that mode.
    bool play(const Shape& shape, const Pattern& arp, const Pattern& strum);
    bool stop();
    // Sets the tempo, kept within MIN_BPM and MAX_BPM.
    bool set_tempo(double bpm);
    // Plucks a single note on the string that suits it, at the lead level.
    bool play_note(int midi);
    bool pluck(int string, int midi, int32_t velocity = Q15_ONE);
    // Plays one step on a shape as a pattern would, hammer ons and pull offs included.
    bool play_step(const Shape& shape, const Step& step);
    bool start_tremolo(int midi);
    bool stop_tremolo();
    // Strength of note mode notes and tremolo picks, where Q15_ONE matches a chord string.
    bool set_lead_level(int32_t q15);
    // Samples between strings within a strum.
    bool set_strum_gap(int samples);
    // Level of the whole mix, for whatever turns it into sound.
    bool set_output_level(int32_t q15);
    bool set_string(StringSetting setting, int32_t value);
    // Passes a looper state to the listener, in order with the other commands.
    bool set_loop_state(int32_t state);

    int sample_rate() const { return bank_.sample_rate(); }
    Mode mode() const { return mode_; }
    double bpm() const { return bpm_; }
    // True from play until stop.
    bool playing() const { return playing_; }
    // The note being tremolo picked, or NO_NOTE.
    int tremolo_midi() const { return tremolo_midi_; }

    // Audio side.

    // Overwrites out with the next count samples, plucking steps as they fall due.
    void render(int32_t* out, int count);
    // The output level as of the last render.
    int32_t output_level() const { return output_level_; }
    // Carries out a command at once, without the queue.
    void apply(const Command& command);
    // Stops and forgets how far the pattern got, so the next chord starts it again.
    void reset();
    // Takes the lead level, strum gap and string settings of another player.
    void follow_sound(const Player& other);
    // Gives a listener the commands that put another player in this one's mode,
    // tempo and playing state, using command to build each one.
    void snapshot(Listener& listener, Command& command) const;

private:
    // One slot stays empty to tell a full queue from an empty one.
    static constexpr uint32_t QUEUE_SIZE = 16;

    Command* next_free();
    void send();
    bool send_kind(Kind kind);
    Timing timing_for(double bpm) const;
    void receive();
    void apply_string(StringSetting setting, int32_t value);
    void start_pattern_step();
    void start_step(const Shape& chord, const Step& step);
    void sound_string(int string, int midi, Articulation articulation, int32_t velocity);
    void finish_legato();
    void cancel_legato();
    void start_strum(const Shape& chord, const Step& step);
    int next_strum_string(int string) const;
    void continue_strum();
    void pick_tremolo();

    StringBank& bank_;
    Listener* listener_ = nullptr;

    Command queue_[QUEUE_SIZE] = {};
    std::atomic<uint32_t> head_{0};
    std::atomic<uint32_t> tail_{0};

    // Control side state.
    Mode mode_ = Mode::Strum;
    double bpm_ = 90.0;
    bool playing_ = false;
    int tremolo_midi_ = NO_NOTE;

    // Audio side state.
    Mode audio_mode_ = Mode::Strum;
    Timing timing_ = {};
    int32_t lead_level_ = Q15_ONE;
    int strum_gap_ = 0;
    int32_t output_level_ = Q15_ONE;
    Chord current_ = {};
    bool has_chord_ = false;
    // The mode and chord the pattern position belongs to.
    bool started_ = false;
    Mode started_mode_ = Mode::Strum;
    Shape started_shape_ = {};
    int step_ = 0;
    int countdown_ = 0;
    bool strumming_ = false;
    Shape strum_chord_ = {};
    Step strum_articulations_ = {};
    int strum_next_ = 0;
    int strum_direction_ = 1;
    int strum_wait_ = 0;
    // Target note for each string with a hammer on or pull off under way, else NO_NOTE.
    int legato_midi_[NUM_STRINGS] = {};
    int legato_wait_ = 0;
    int tremolo_string_ = 0;
    int tremolo_note_ = NO_NOTE;
    int tremolo_wait_ = 0;
    bool tremolo_up_ = false;
};
