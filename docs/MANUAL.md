# Guitar Synth manual

A pocket instrument that plays guitar chords, arpeggios and single notes. Press
a number to play, and use the other keys to change what the numbers do.

## Getting started

1. Plug headphones or a speaker into the DAC's jack.
2. Power the Pico over USB.
3. Press **1**. A C chord starts strumming.
4. Press **ENTER** to stop. The strings ring out and fade.

The instrument starts with your saved settings. If you have never saved, it
starts in strum mode, in C major, at 90 beats per minute.

## The keys

```
+-------+-------+-------+-------+
| CHORD |  ARP  | STRUM | NOTE  |
+-------+-------+-------+-------+
|   7   |   8   |   9   |  UP   |
+-------+-------+-------+-------+
|   4   |   5   |   6   | DOWN  |
+-------+-------+-------+-------+
|   1   |   2   |   3   |       |
+-------+-------+-------+ ENTER |
|     SHIFT     | LOOP  |       |
+---------------+-------+-------+
```

**SHIFT is not held down.** Press it, let go, then press the next key. The
screen shows `shift` while it is waiting. Press SHIFT again to cancel. In this
manual, "SHIFT 5" means press SHIFT and then 5.

### Keys that work on most pages

| Keys | What they do |
|---|---|
| STRUM | Strum mode. Pressed again while playing in strum mode, opens the strum patterns |
| ARP | Arpeggio mode. Pressed again while playing in arpeggio mode, opens the arp patterns |
| NOTE | Note mode. Pressed again while playing in note mode, opens the scale page |
| SHIFT NOTE | Turns tremolo picking on or off (switches to note mode first if needed) |
| CHORD | Opens the chord page |
| SHIFT CHORD | Opens or closes the sound page |
| LOOP | Records, plays and stops the loop |
| SHIFT LOOP | Stops or erases the loop |

Some pages use LOOP for something else. Those pages say so below.

### About the STOP key

Some builds wired on a full 5 by 4 grid have a STOP key in the bottom row, third
column. The circuit board does not. ENTER stops playing on the play page. The
two things only STOP can do are discarding changes in the pattern editor and the
scale editor. Without a STOP key, you need to type a space over USB serial (see
[Using a computer](#using-a-computer)).

## The screen

On most pages the screen is laid out like this:

```
C major          loop     key, and the state of the loop
strum  shift              mode or page name, and shift if waiting
1 C                       details for the page
  x  3  2  0  1  0
```

The editing views use all four lines for their own details.

The tempo and most messages, such as `stop` or `loop is empty`, are only shown
over USB serial.

## Play page

This is where you start. ARP, STRUM and NOTE choose what the number keys do.

### Strum and arpeggio modes

Each number plays a chord and keeps repeating its pattern until you stop it or
play another chord. In C major:

| Key | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Chord | C | Dm | Em | F | G | Am | Bdim | C | Dm |

The screen shows the key you pressed, the chord name, and the fret of each
string from low E to high e. `x` means the string is not played.

| Keys | What they do |
|---|---|
| 1 to 9 | Play a chord |
| UP / DOWN | Move the last chord you played to the next or previous pattern (slots 1 to 9) |
| SHIFT UP / SHIFT DOWN | Tempo up or down by 5 beats per minute (40 to 240) |
| ENTER | Stop playing |
| SHIFT ENTER | Stop and save your settings |

Every chord key has its own strum pattern and its own arpeggio pattern, so UP
and DOWN only change the chord you played last.

### Note mode

Each number plays one note. In C major the keys start as:

| Key | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Note | C3 | D3 | E3 | F3 | G3 | A3 | B3 | C4 | D4 |

The screen shows the note and the guitar string it is played on. Strings are
numbered 1 (high e) to 6 (low E).

| Keys | What they do |
|---|---|
| 1 to 9 | Play a note |
| UP / DOWN | Octave up or down. The screen shows the new range |
| SHIFT UP / SHIFT DOWN | Tempo up or down by 5 |
| SHIFT NOTE | Tremolo on or off |
| NOTE | Open the scale page |
| ENTER | Stop playing and tremolo |
| SHIFT ENTER | Stop and save your settings |

**Tremolo:** with tremolo on, a number picks its note over and over in time with
the tempo. Press another number to move to that note, or the same number to
stop. Changing mode turns tremolo off.

## Chord page

Press **CHORD** to open it. Playing stops, but a running loop carries on. Here
you change the key and the chord shapes.

The screen shows the key and the preset in use.

| Keys | What they do |
|---|---|
| 1 to 9 | Strum that chord and open its editor |
| UP / DOWN | Raise or lower the key by a semitone |
| SHIFT 1 to 9 | Make that key's chord the root, so key 1 now plays it |
| CHORD | Switch between the `open` and `barre` presets |
| ENTER | Back to playing |

**Changing the root** gives you the other modes. In C major, SHIFT 6 makes A
minor the root, so key 1 plays Am and the screen shows `A minor`. To go back,
use SHIFT with whichever number now plays C (here, SHIFT 3).

The presets only affect chords you have not edited.

### Chord editor

```
1 C edited
  E  A  D  G  B  e
  x  3  2  0  1  0
                 ^       the chosen string
```

The number keys work like arrows: 4 and 6 are left and right, 8 and 2 are up and
down.

| Keys | What they do |
|---|---|
| 4 / 6 | Choose a string |
| 8 / 2 | Move that string up or down a fret |
| UP / DOWN | Move the whole shape up or down the neck |
| 5 | Strum the chord |
| LOOP | Mute or unmute the chosen string |
| SHIFT LOOP | Put the preset's shape back |
| ENTER | Back to the chord page |
| CHORD | Also back to the chord page |

Changes take effect straight away. An edited chord keeps its shape when you
change key, and at least one string must stay unmuted.

## Pattern pages

Strum mode and arpeggio mode each have nine pattern slots of their own. To open
the page, press **STRUM** while already in strum mode, or **ARP** while already
in arpeggio mode. A chord that was playing keeps playing.

The screen shows the last chord you played, its slot, and that slot's pattern.

| Keys | What they do |
|---|---|
| 1 to 9 | Edit that slot |
| SHIFT 1 to 9 | Give the last chord you played that slot |
| UP / DOWN | Tempo up or down by 1 |
| SHIFT UP / SHIFT DOWN | Tempo up or down by 5 |
| ENTER, or the mode key again | Back to playing |

To set up a different chord, go back to playing, press that chord, and open the
page again.

### Built in patterns

| Slot | Strum (D down, U up, . rest) | Arpeggio (strings picked, in order) |
|---|---|---|
| 1 | `D.DU.UDU` | 6 3 2 1 4 3 2 3 |
| 2 | `D.D.D.D.` | 6 4 3 2 1 2 3 4 |
| 3 | `D.DUD.DU` | 6+1 3 2 3 4+1 3 2 3 |
| 4 | `DUDUDUDU` | 6 2 4 3 5 2 4 3 |

Slots 5 to 9 start as copies of slot 1. All chords start on slot 1.

### Reading a pattern on the screen

Each character is one step.

| Mark | Meaning |
|---|---|
| `D` / `U` | Down or up strum on all strings |
| `d` / `u` | Down or up strum on some strings |
| `1` to `6` | Pick that string |
| `+` | Pick several strings together |
| `.` | Rest. The strings keep ringing |

A strum step lasts half a beat and an arpeggio step lasts a whole beat.

### Step editor

Opening a slot stops the playing and shows step 1. You edit a copy of the
pattern.

```
arp 1  1/8               mode, slot, step number and pattern length
63214323                 the whole pattern
^                        the current step
6o 5. 4. 3. 2. 1.        what each string does in this step
```

The marks on the bottom line are `.` not played, `o` picked, `h` hammer on,
`p` pull off, and `D` or `U` strummed.

| Keys | What they do |
|---|---|
| 1 to 6, in arpeggio | Cycle that string: off, pick, hammer on, pull off |
| UP / DOWN, in strum | Make the step an up or down strum |
| 1 to 6, in strum | Add or remove that string from the strum |
| ENTER | Next step. On the last step, adds a new one (up to 16) |
| SHIFT 4 / SHIFT 6 | Previous or next step, without adding any |
| LOOP | Make the step a rest |
| SHIFT LOOP | Delete the step |
| 8 | Start or stop hearing the pattern on repeat. `loop` shows on screen |
| 9 | Choose which chords use this slot |
| SHIFT ENTER | Save and go back to the pattern page |
| STOP | Discard changes (serial space on the circuit board) |

In strum mode, a rest needs UP or DOWN before you can change its strings.

**Leaving the editor any other way saves your changes.** This includes ARP,
STRUM, NOTE, CHORD and SHIFT CHORD.

### Choosing chords for a slot

Press **9** in the step editor. The screen lists the chord keys that use this
slot.

| Keys | What they do |
|---|---|
| 1 to 9 | Make that chord key use this slot |
| LOOP | Make every chord key use this slot |
| ENTER | Back to the step editor |

These changes happen at once, and discarding the pattern does not undo them.

## Scale page

This chooses the notes that note mode plays. To open it, press **NOTE** while
already in note mode.

```
C major
scale  oct +0            octave
1 major                  chosen scale, with * if you have edited it
C D E F G A B C D        the notes on keys 1 to 9
```

| Keys | What they do |
|---|---|
| 1 to 9 | Choose a scale |
| SHIFT 1 to 9 | Edit that scale |
| UP / DOWN | Octave up or down |
| SHIFT UP / SHIFT DOWN | Tempo up or down by 5 |
| NOTE or ENTER | Back to playing |

### The scales

| Key | Scale |
|---|---|
| 1 | The mode of the current root: major, dorian, phrygian, lydian, mixolydian, minor or locrian |
| 2 | Major or minor pentatonic, to suit the root chord |
| 3 | Major or minor blues, to suit the root chord |
| 4 | Dorian |
| 5 | Mixolydian |
| 6 | Harmonic minor |
| 7 | Melodic minor |
| 8 | Phrygian dominant |
| 9 | Lydian |

All of them start on the root note.

### Scale editor

You edit a copy of the nine notes, so each number key can play any note you
like, from one octave below the root to two octaves above it.

```
1 major*                 * means it differs from the built in scale
C D E F G A B C D
    ^                    the chosen key
key 3  E3
```

| Keys | What they do |
|---|---|
| 4 / 6 | Choose which key to change |
| 8 / 2 | Raise or lower its note by a semitone |
| LOOP | Put the built in notes back |
| SHIFT ENTER | Save and go back to the scale page |
| STOP | Discard changes (serial space on the circuit board) |

**Leaving the editor any other way saves your changes.**

## Sound page

Press **SHIFT CHORD** from any page. A chord that was playing keeps playing, so
you can hear each change as you make it.

```
C major
sound
1 volume                 chosen setting
0.5    #######-------    value, and where it sits in its range
```

| Keys | What they do |
|---|---|
| 1 to 7 | Choose a setting |
| UP / DOWN | Change it by a small step |
| SHIFT UP / SHIFT DOWN | Change it by a large step |
| LOOP | Put it back to its starting value |
| 8 | Strum the last chord you played |
| 9 | Play the note on key 1 |
| ENTER or SHIFT CHORD | Back to playing |

| Key | Setting | What it changes | Start | Range | Small / large step |
|---|---|---|---|---|---|
| 1 | volume | Output level, on a curve | 0.5 | 0 to 1 | 0.02 / 0.1 |
| 2 | lead | How loud note mode is compared with chords | 1.5x | 0.25x to 3x | 0.05 / 0.25 |
| 3 | warmth | How quickly the overtones fade | 80 | 0 to 100 | 5 / 20 |
| 4 | brightness | How sharp each pluck starts | 30 | 5 to 100 | 5 / 20 |
| 5 | sustain | How long a note rings | 4 s | 0.5 to 10 s | 0.25 / 1 s |
| 6 | pick position | Where along the string it is plucked | 22% | 5 to 50% | 1 / 5% |
| 7 | strum gap | Time between strings in a strum | 12 ms | 1 to 40 ms | 1 / 5 ms |

## Looper

The looper records what you play and repeats it, so you can play over the top.
It works from the play page, the chord page, the pattern page and the scale
page, but not inside their editors or on the sound page.

| The loop is | LOOP | SHIFT LOOP | Screen |
|---|---|---|---|
| Empty | Start recording | Nothing | (blank) |
| Recording | Finish and play it back | Throw it away | `rec` |
| Playing | Stop | Stop | `loop` |
| Stopped | Play from the start | Erase | `(loop)` |

To make a loop:

1. Press **LOOP**, and play your chords or notes.
2. Press **LOOP** again in time with the music. Your live playing stops and the
   loop takes over.
3. Play over it.

Things to know:

* ENTER stops your live playing only. Use LOOP to stop the loop.
* The loop keeps the chords, patterns and tempo it was recorded with.
* Sound page settings apply to the loop as well, even after recording.
* A very long, busy loop can run out of room, and later changes are left out.
* The loop is lost when the power is off.

## Saving your settings

Press **SHIFT ENTER on the play page**. The screen shows `saved`. The sound
drops out for a moment while it writes.

| Saved | Not saved |
|---|---|
| Key, root, preset, scale and octave | The loop |
| Chord, scale and pattern edits | Tremolo on or off |
| Which pattern each chord uses | |
| Sound page settings | |
| Tempo and mode | |

Anything you change and do not save is lost at power off.

**Factory reset:** hold **SHIFT** while plugging in. The screen shows
`settings reset`.

## Using a computer

Connect to the Pico's USB serial port to see the messages and to play from the
computer keyboard:

```
screen /dev/tty.usbmodem*
```

Press Ctrl-A then K to leave. A list of keys is printed when you connect.

| Instrument key | Computer key |
|---|---|
| 1 to 9 | 1 to 9 |
| CHORD | c |
| ARP | a |
| STRUM | s |
| NOTE | d |
| SHIFT | z |
| LOOP | x |
| UP | ] |
| DOWN | [ |
| ENTER | enter |
| STOP | space |
| Show tempo and audio load | ? |

The firmware can be built to take numpad characters instead, by changing
`LAYOUT` in `main.cpp`.
