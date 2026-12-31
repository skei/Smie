@part The modules
@intro All {modules} modules and {containers} containers, with a small graph for each, what they are good for, and where to read more. This part is for looking things up, but it is also nice to read in a chair, with Smie open beside you.

# All the modules

## How to read this part

{^modules}There is one chapter for each group, in the same order as you would build a sound. Each module has:

- **what it does**, in the words that are in the file itself, and in the line at the bottom of the window
- **a small graph** with it. These work: they are in `examples/setups/`, with the same names, and *Open its setup*, in the menu on the right button on a module, opens the one with that module. The ones without `audio_in` play notes, and the others are effects
- **how to use it**, and things to try
- **the table** with all inputs and outputs. *Starts at* is what a value is when you haven't touched it, and *log* means that the same distance on the knob is the same ratio, as it should be for frequencies and times
- **facts**: if it is late, if it can be used in a loop, which units it uses, and the file
- **the whole source code**, when it is short. Even if you never write code, look at some. `add` is six lines
- **links** to read more about the technique

## The groups

!module_table

## The ones you need first

{^modules!the first ones to learn}You can make nearly everything with a dozen:

| | |
|---|---|
| `notes`, `envelope`, `voices` | keys, and what they do to a sound |
| `saw`, `sine`, `noise` | sound |
| `filter`, `ladder` | color |
| `multiply`, `mix`, `gain` | putting things together |
| `lfo`, `scale` | movement |
| `delay`, `reverb` | space |

Learn these well, and add one new each week. That is how it was done with the large modular systems too, for another reason: they cost a month's pay each.

## Which one should I use?

{^modules!which one}There are often several for the same job.

| for | the easy one | the ones with more |
|---|---|---|
| a filter | `filter`: clean, three kinds at once | `ladder` warm and dirty, `comb` metallic, `notch` a hole, `allpass` and `phaser`, `morph` from one kind to the next, `resonator` rings, `vowel` speaks, `eq` and `equalizer` for mixing |
| many oscillators | `saws` | `two_saws`, or several `saw` in a container |
| distortion | `drive` | `clean_drive` without harsh tones, `fold` for the metallic, `shaper` where you draw the curve, `crush` for old computers, `wavelet_crush` for broken files, `tape` |
| echo | `delay`, in a loop you make | `echoes`, where you drag them |
| reverb | `reverb` | `convolution` for real rooms, `room` with walls that move |
| loudness | `volume` in dB | `compressor`, `limiter`, `gate`. In a voice: `multiply` with an `envelope` |
| a sequencer | `sequencer` | `steps` for values, `drum_grid`, `lanes`, and `arp` for what you hold |
| a level that follows a sound | `follower` | `rms` slower and more like the ear, `hits` for drums |
| frequencies | `to_spectrum` and the group *spectrum* | `octaves` when it must be quick |
| time that stretches | `paulstretch` for a file | `stretch` for what comes in, `grains` for a cloud, `freeze` for standing still |

## In Smie and elsewhere

{^other modulars!names of modules}If you come from another program, this is what things are called.

| Smie | Reaktor | Pure Data | SynthEdit | Bitwig Grid | VCV Rack |
|---|---|---|---|---|---|
| graph | instrument, structure | patch | structure | patch | patch |
| container | macro | subpatch, abstraction | container | none | none |
| module | module, core cell | object, external | module | module | module |
| signal and param | audio and event | signal (`~`) and message | audio and control | all signal | all voltage |
| front | panel | graph on parent | panel | none | the modules |
| `notes` | Note Pitch, Gate | `notein` | MIDI to CV | Pitch, Gate | MIDI-CV |
| `multiply` | Multiply | `*~` | VCA | Multiply | VCA |
| `scale` | Audio Lin | `expr`, `*`, `+` | Range Adjuster | Value scaling | Offset and scale |
| `hold` | Sample & Hold | `samphold~` | Sample and Hold | Sample / Hold | S&H |
| `phasor` | Ramp, Geiger | `phasor~` | Phasor | Phasor | none |
| `delay1` | Unit Delay | none, a block | none, a block | Long Delay | always there |

The names in the other programs change with their versions, so take this as a hint about where to look.
