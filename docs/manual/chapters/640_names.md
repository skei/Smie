# Names you can use in the code

{^names in the code}{^reserved names}All of it in one place. The words in the right column say where it can be used. *all* is `init:`, `block:`, `early:` and `sample:`.

**About the sound**

| name | what it is | where |
|---|---|---|
| `s.name` {^s.} | what you have written in `state:` | all, and to read in `gfx:` and `mouse:` |
| `sr` {^sr} | the sample rate, in Hz. Higher in an oversampled container | all, and `prepare:` |
| *the name of a param* | its value | all but `init:`, and `gfx:`. It can be changed in `mouse:` |
| *the name of a signal in* | this sample | `sample:` |
| *the name of an output* | what you set | signals in `sample:` or `early:`, params in `block:` |
| `tables.name` {^tables.} | what is in `tables:` | everywhere but `init:`. Filled in in `prepare:` |
| `files.name` {^files.} | a sound file. Write `.left`, `.right`, `.length` or `.rate` after it | everywhere |
| *the name of a list* | `values` in the header: `steps[3]` | everywhere with params. It can be changed in `mouse:` |
| `latency` {^latency!in the code} | the one that is chosen, in seconds, for modules that say `latency a or b c` | all, and `prepare:` |
| `frames` {^frames} | how many samples are in this block, 1 to 64 | `block:` |

**About the song**

| name | what it is |
|---|---|
| `song_beat` {^song_beat} | where we are, in quarter notes. A `double` |
| `song_tempo` {^song_tempo} | beats per minute |
| `song_playing` {^song_playing} | 1 or 0 |

**Which copy it is** (in a container with many of the same, see [[Many of the same]])

| name | what it is |
|---|---|
| `copy_number` {^copy_number} | 0 in the first, 1 in the next. 0 outside of such a container |
| `copy_count` {^copy_count} | how many are on. In `init:` the most there can be. 1 outside |
| `copy_start` {^copy_start} | 0 to 1, spread out evenly: where a wave should begin |
| `copy_seed` {^copy_seed} | a whole number to add to the seed of something random |

**About this note** (only in the voices, else 0)

| name | what it is |
|---|---|
| `note_key` {^note_key} | 0 to 127 |
| `note_pitch` {^note_pitch} | the same, but it glides, and a module with `voices start` can move it |
| `note_velocity` {^note_velocity} | 0 to 1 |
| `note_gate` {^note_gate} | 1 while the key is down |
| `note_release` {^note_release} | how fast it was let go, 0 to 1 |
| `note_bend` {^note_bend} | semitones |
| `note_pressure` {^note_pressure}, `note_timbre` {^note_timbre} | 0 to 1 |
| `voice_busy` {^voice_busy} | set it to 1 in `sample:` to keep the voice alive after the key is up |

**About the keyboard** (all modules)

| name | what it is |
|---|---|
| `midi_controls[n]` {^midi_controls} | controller n, 0 to 1, or -1 until it has been moved |
| `last_note_key`, `last_note_gate`, `last_note_velocity`, `last_note_bend` {^last_note_key} | the last key |
| `last_note_number` {^last_note_number} | how many notes there have been. Different from last time = a new one |
| `last_note_held` {^last_note_held} | how many keys are down, up to 16 |
| `last_note_keys[i]`, `last_note_velocities[i]` {^last_note_keys} | those keys, in the order they were hit |

**Sending notes** (in `block:` and `sample:`)

| name | what it does |
|---|---|
| `note_send(channel,key,velocity);` {^note_send} | starts a note. Velocity 0 ends it |
| `note_send_bend(semitones);` {^note_send_bend} | bends it |
| `note_send_pressure(value);`, `note_send_timbre(value);` {^note_send_pressure} | the same for pressure and timbre |
| `midi_send(status,data1,data2);` {^midi_send} | any other midi message |

**In and out of the plugin** (what `audio_in` and the others use)

| name | what it is |
|---|---|
| `main_in_left`, `main_in_right` {^main_in_left} | what comes in to the plugin |
| `main_side_left`, `main_side_right` {^main_side_left} | the sidechain |
| `main_out_left`, `main_out_right` {^main_out_left} | what goes out. Add to it with `+=` |
| `more_out_left[n]`, `more_out_right[n]` {^more_out_left} | outputs 2 to 8. 0 is output 2 |

**Drawing** (`gfx:`): everything that begins with `gfx_`, and `mouse_x`, `mouse_y`, `mouse_over`, `mouse_down`, `mouse_keep`. **Clicking** (`mouse:`): everything that begins with `mouse_`, and `gfx_w` and `gfx_h`. See [[Pictures and the mouse]].

**From C:** `math.h`, `stdint.h` and `string.h` are there already. Others are brought in with `#include` in `include:`.

## Names you can't use

For pins, for modules and for what is in `state:`: words that belong to C, everything that begins with `gfx_`, `mouse_` or `_`, and the names above. Smie says so when you try. These are the ones it knows:

!reserved

## All the words in the header

{^module!words in the header}

| word | what it does |
|---|---|
| `module` | the name. The same as the file |
| `version` | a number, for you |
| `group` {^group!of a module} | where it is in the list. A new name makes a new group |
| `in`, `out` | pins: `signal`, `param`, `spectrum`, `picture` or `values`, and after that `=`, `or`, `min`, `max`, `unit`, `scale log`, `face`, `show`, `smooth`, `like` |
| `voices` {^voices!in a module} | `start`, `mix` or `last` |
| `tail` {^tail!in a module} | for how many seconds it can be heard after the sound has stopped |
| `latency` {^latency!in a module} | how late it is, in seconds. With `or`, the user can choose |
| `uses` {^uses} | units |
| `link` {^link}, `package` {^package} | libraries |
| `file` {^file!in a module} | a sound file that the user chooses |
| `picture` {^picture!in a module} | a picture file |
| `values` {^values!in a module} | a list of numbers that is saved |
| `size` {^size!in a module} | how large the picture is |
| `meter` {^meter!in a module} | shows a variable from `state:` |
| `main` {^main!in a module} | which knobs are the most important |
| `icon` {^icon!in a module} | what the module looks like when it is small: the name of a module with the icon you want, like `icon filter`, or a drawing |
| `takes` {^takes} | midi that shouldn't go through a note effect, because this module uses it |
| `key_names` {^key_names} | the keys it plays, for names in the DAW |

And `in param` has these for the look: `face knob`, `slider`, `number`, `switch`, `button`, `none` or `gfx`, and `show whole`, `show rounded`, or names like `show up/down/random`.
