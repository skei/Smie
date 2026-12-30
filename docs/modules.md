# Modules, code generation, export

Status: the parts marked **built** exist and are tested. The rest is a proposal.

## What the prototype proved

About 300 lines: `.mod` files, a graph with loop checking, generated C, and a small FLTK editor. The core is
sound and worth porting. Good choices to keep:

- modules are text files with declared pins and separate `state:` and `sample:` sections
- `#line` points compiler errors at the `.mod` file, not the generated code
- loading is all or nothing, so work is never half-loaded
- no GUI code in the core

I tested the generated code by compiling it in several ways. Times are ranges over four runs on a shared
4-core cloud machine, so read them as rough sizes, not as a benchmark. The graph is N times
sine -> gain -> output.

| | compile, 90 modules | compile, 900 modules | 1 s of audio, 900 modules |
|---|---|---|---|
| TCC in memory | 5-7 ms | 7-14 ms | 160-280 ms |
| gcc -O2 to .so | 95-130 ms | 640-930 ms | 90-140 ms |
| clang -O2 to .so | 105-160 ms | 510-600 ms | 105-150 ms |

- TCC, gcc -O2 and clang gave **bit-identical** output. gcc with `-ffast-math` differed by about 0.000004.
- A typing error in a module came back from TCC as `gain.mod:6: error: 'gian' undeclared`: right file, right line.

**Conclusion then:** (2026-12-27, later the same day we chose gcc for both, see decision 17) TCC compiles fast enough to do it on every edit, and its code ran 1.3-2 times slower
than gcc -O2 on the largest graph. (This test spends most of its time in `sinf`. Filters and mixing may show a larger gap.) So use both: TCC at once, gcc or clang in
the background, then swap when it is ready.

### What was changed (built)

| in the prototype | problem | change |
|---|---|---|
| values are written into the code | every knob movement needs a recompile | parameter memory |
| `std::to_string` for values | six decimals: 0.0000004 becomes 0 | shortest text that reads back as the same number. Ignores the locale |
| wires refer to node numbers | deleting a node renumbers, bad for diffs and undo | the name is the id |
| all pins are `float` in the code | no control or event signals | pin types below |
| one global state | only one instance per process | state struct passed as pointer |
| an unknown module rejects the whole graph | one missing file and nothing opens | the graph opens and can be saved, but not compiled |

## Module file (built)

Smie's editor makes one with *New module* (Ctrl+M). Any other text editor works too.

```
module onepole
version 1
in  signal in
in  param  cutoff = 1000 min 20 max 20000 unit Hz
out signal out
state:
    float z;
    float a;
block:
    s.a = 1.0f - expf(-6.2831853f * cutoff / sr);
sample:
    s.z += s.a * (in - s.z);
    out = s.z;
```

The lines before the first section describe the module. `#` starts a comment there. Inside a section it is ordinary C.

| pin | |
|---|---|
| `in signal x = 0.5` | one value per sample. The number is used when nothing is connected, 0 if left out |
| | in the inspector you can type another number for one module in the graph. It is `set lp.in 0.5` in the graph file, the same as for params |
| `in signal right = left` | uses the same as another input, when nothing is connected |
| `in signal b = a or c` | the same as `a` if that is connected, else the same as `c` |
| `in param x = 1 min 0 max 2 unit Hz` | one value per block. Can become a knob. Without min and max it is 0 to 1. Add `scale log` for frequencies and times: the same distance on the knob is the same ratio. Then min must be above 0 |
| `in spectrum x`, `out spectrum x` | all the frequencies in a sound, see [Wires with a spectrum](#wires-with-a-spectrum-built) |
| `out signal x`, `out param x` | outputs. They are 0 unless the code sets them |

| section | runs | can use |
|---|---|---|
| `include:` | not at all: functions and tables, written once per module type | |
| `state:` | not at all: variables that are remembered, reached as `s.name` | |
| `tables:` | not at all: variables that are the same for everybody, reached as `tables.name` | |
| `prepare:` | once, when the plugin starts. Fills in the tables | tables, `sr` |
| `close:` | when the plugin stops, and before `prepare:` runs again. Only needed with [libraries](#libraries-built) | tables, `sr` |
| `init:` | when the sound starts or is reset. The state is all zeros before it | state, `sr` |
| `block:` | once per block, which is never more than 64 samples. Sets the param outputs | state, `sr`, params |
| `early:` | every sample, before all modules. Sets the signal outputs from the state | state, `sr`, params |
| `sample:` | every sample. Sets the signal outputs | everything |
| `gfx:` | about 30 times a second, while somebody looks at it | see [Modules that draw](#modules-that-draw-built) |
| `mouse:` | when somebody clicks or drags in the picture | see [The mouse in the picture](#the-mouse-in-the-picture-built) |

`sr` is the sample rate. `math.h`, `stdint.h` and `string.h` are included. A block can be as short as one sample,
because it is split where a parameter changes.

**Modules that ring.** A module that is heard after the sound that comes in has stopped, like `reverb.mod`, says for how long with `tail time`, before the first section.
It is a number of seconds, or a piece of C that gives one, and can use the module's own params: `tail time * 2`, or `tail 1e9f` for forever. Until it is 60 dB softer is fine. Smie adds them together
along the slowest way to `audio_out` each time a block has been played, and tells the host, so a track isn't stopped or cut before it is silent. When the wires go in a loop, like in `echo.graph`,
nobody knows how long it takes, and Smie says forever. The same goes for a graph that plays by itself. In the C code it is `smie_echo_get_tail`.

**Names on the keys.** `key_names low high` before the first section says that the module plays the keys from the param `low` to the param `high`. When it is four keys or less, the DAW gets a name for them,
from what the module is called in the graph: `kick_key` is *kick*, and `open_hat_key` is *open hat*. If it only has a number, like `key_range1`, it is the name of the container it is in, or none.
A key that a wire decides has no name, and in an exported plugin neither has one with a knob. The panel *Keys* shows the name when the mouse is over the key. Only for CLAP. In Bitwig they are in the drum view of the clip editor, and not beside the ordinary keyboard. See `key_range.mod`.

**Midi that goes on.** A graph with only notes sends on what it doesn't use: pitch bend, pressure for the channel, controllers and programs. A module that uses one of them says so before the first section,
and then it isn't sent twice: `takes bend exact` is true when the input `exact` is connected, or is 1. It can be `bend`, `pressure`, `timbre` (controller 74), or `controller`, and then the input is the number of it.
`plugin pass no` in the graph turns all of it off, and then the first line is `smie-graph 9`. See `note_out.mod` and `control.mod`.

**Late modules.** A module that has to wait before it can answer, like `limiter.mod`, says so with `latency 0.002` before the first section, in seconds. Smie adds them together
along the slowest way through the graph, and tells the host, which then plays the other tracks later too. Inside the graph nothing is moved: if a sound is split, and only one half goes through a late module,
the other half comes first.

**Tables.** The state is there once for each module, and once for each note in a synth. Something large that never changes, like the waves in `wavetable.mod`, would take a lot of memory that way.
Put it in `tables:`, and calculate it in `prepare:`. Then there is one in the plugin for all modules of the same type, and all notes. All the other sections can read it as `tables.name`, but must not change it.
`prepare:` only knows `sr`, not the params, and it can take some milliseconds, because nothing is played yet. The two sections belong together.

**Sound files.** `file sound` before the first section says that the module can use a sound file (.wav, .flac or .aiff), and the inspector gets a button where you choose it. In the code it is `files.sound.left`, `files.sound.right`,
`files.sound.length` (in samples, 0 if there is no file) and `files.sound.rate`. All sections can read them, also `prepare:`. With one channel, right is the same as left. A module can have several files, with different names.
Because each module can have its own file, `tables:` is there once for each module then, and not once for each type. `tail` can use the length too. See `sampler.mod`, `wavetable_file.mod` and `convolution.mod`.

The files in `sounds/`, or in your own folder with sounds, are in the menu, and the graph only remembers the name. Other files are remembered with the whole path. If a file is gone, Smie says so, and the rest still plays.
When you export, the sounds become C code in a file beside the rest, `smie_name_sounds.h`. So the plugin is still one file, and depends on nothing. There is room for four minutes, or two in stereo, and long sounds take some time to compile.

**Units.** Functions that several modules use can be in an ordinary C file beside the modules, like `modules/tools.h`. That is called a unit. Write `uses tools` before the first section to bring it in. Several names on the line are fine.
A unit is written in the code once, before the modules, however many modules use it, and the exported code still depends on nothing. Let the functions be `static inline`, and begin their names with the name of the unit,
so they don't get in the way of others. A unit can define types too, for `state:`. It can't use what belongs to a module, like `s`, `sr` or `song_beat`: send it as an argument. Drawing works the same way, see [Your own functions for drawing](#your-own-functions-for-drawing).
If you have your own folder with modules, a unit there is used instead of one with the same name that comes with Smie. *Edit the units it uses*, with the right button on a module, opens the files, and when you save one, all modules that use it are tried.

| unit | what is in it |
|---|---|
| `fft` | frequencies, see below |
| `wavelets` | octaves instead of frequencies, for `octaves`, `split_hits` and `wavelet_crush`. The high ones are quick and the low ones slow, so a hit stays a hit. How to use it is at the top of `wavelets.h` |
| `lpc` | the shape a mouth gives a sound: take it away, move it, or give it to another sound, without being late. For `voice_shape` and `voice_size`. It needs `fft` too: `uses fft lpc`. How to use it is at the top of `lpc.h` |
| `gfx` | more to draw with: shapes, waves, light, colors, knobs and meters, 3d. See [Modules that draw](#modules-that-draw-built) |
| `listen` | finds where something begins in a sound |
| `polyblep` | sharp edges without the false tones |
| `wavetable` | what `wavetable` and `wavetable_file` share |
| `dynamics` | the picture of how loud the sound was, with a line and dots to drag, for `compressor`, `gate` and `limiter`. The dots and the texts are used in `equalizer`, `echoes` and `shaper` too |
| `timeline` | lanes with blocks that you draw, move and make longer, in time with the song, with patterns, random blocks and keys, for `timeline` and `lanes` |
| `widgets` | things to drag, without any sound: a pad with two directions, a path through points, a curve that is drawn and bent, a bar with two ends, a row of numbers to choose from. For `xy_pad`, `range`, `bend`, `curve_points` and `time_curve`, and for your own. See [Widgets for your own modules](#widgets-for-your-own-modules) |
| `crossover` | the sound in 1 to 8 parts, from low to high, and the picture to drag them in, for `band_levels`, `band_compressor` and `band_split`. It needs two more: `uses gfx fft crossover`. How to use it is at the top of `crossover.h` |
| `clouds` | for sound that is stretched until it is a cloud |
| `convolve` | for the sound of a room, from a recording |
| `pipe` | parts for instruments that are blown |

Each one begins with a comment that says how it is used.

**Frequencies.** `fft.h` is there already. It has a plain `fft(re,im,size)`, and `fft_sound`, which does everything around it when a sound is changed while it plays: it collects the samples, and puts the pieces together again.
This makes every second frequency silent:

```
module holes
uses fft
latency 0.05
tail 0.1
in signal in
out signal out
state:
    fft_sound sound;
init:
    fft_start(&s.sound,0.05f,sr);
sample:
    if (fft_next(&s.sound,in,&out)) {
      for (int i=1; i<=s.sound.size/2; i+=2) s.sound.re[i] = s.sound.im[i] = 0.0f;
      fft_finish(&s.sound);
    }
```

To let the user choose, write `latency 0.05 or 0.025 0.1`. The first is the usual one. Then the inspector has a menu, and `latency` in the code is the number that is chosen, so the line in `init:` is `fft_start(&s.sound,latency,sr);`. `tail 2.0f * latency` works too. It isn't a param: when it is changed, the module begins again, and the host is told. In the graph file it is a line, `latency <node> 0.1`, and only if it isn't the usual one.

What comes out is 0.05 s late, at all sample rates. A shorter time follows fast changes better, and a longer time separates deep tones better. `denoise.mod`, `freeze.mod`, `pitch_shift.mod`, `vocoder.mod` and `spectrum.mod` use it.
A module like this in a voice needs about 300 kB for each note.

**Hearing where something begins.** `listen.h` is made with `fft.h`, for modules that wait for something to happen: write `uses fft listen`. It says how much louder the sound got since a moment ago, between two frequencies.
A steady sound gives 0, however loud it is. See `hits.mod`, which opens a gate, and `beat.mod`, which finds out how often it happens.

**Avoid clicks.** A param jumps once per block (at most 64 samples), and with a knob you hear the steps if it multiplies the sound. Add `smooth 0.01` to the line of the param, as in
`gain.mod`, and in `early:` and `sample:` it moves to the new value in about that many seconds. `block:` and `gfx:` see the new value at once. If you need
something else, like smoothing what you have calculated from the param, do it in the module, as `volume.mod` does.

A param output can also be connected to a signal input, and the other way around:

- **Signal to param:** the param gets the last sample of the block before (at most 64 samples late), kept inside its min and max. In the first block it is
  the value set on the module. Because of the waiting, this is also a place where a loop is allowed, without a `delay1`.
  From the voices to something after them, the voices are added together first.
- **Math on params:** a module with nothing but a `sample:` section, like `multiply` and `scale`, runs once per block instead when only params come in. Then
  what comes out is a param too, and nothing has to wait. The pin turns blue. Nothing special is needed in the module.

The comment after a pin is shown in the window, when the mouse is over the pin.

### Libraries (built)

A module can use a library that is installed on your machine. `#include` its file in `include:`, and name the library before the first section, without `lib` and `.so`:

```
module checksum
link z
in signal in
out signal out
include:
    #include <zlib.h>
sample:
    out = (float)(crc32(0,(const unsigned char*)&in,4) & 255) / 255.0f;
```

- Several names on the line are fine. In a `.h` file that modules use, it is a comment: `// link: z`. Then all modules with `uses` get it.
- **An exported plugin needs the library too, where it is used.** Without it, the DAW can't load the plugin at all. Smie says so when you export, and so does `smie-cli`. In the exported C code it is in the comment at the top of the `.h` file.
- `link :libz.a` puts the library inside the plugin instead, and then nothing is needed afterwards. It only works if that file is installed, and was made with `-fPIC`. Smie says so if it wasn't.
- If the library or its `.h` files aren't there when you play or export, you get a message with the line that asks for it. Many systems have them in a package of their own, called something with `-dev` or `-devel`.
- Some libraries have their files in unusual places, or need several others. Then write `package cairo` instead of `link cairo`, and `pkg-config` finds the rest. It must be installed, and `pkg-config --list-all` shows the names it knows.
  In a `.h` file it is `// package: cairo`.
- For a library you have built yourself, tell Smie where it is, in `~/.config/smie/settings.cfg`. There can be several lines:

  ```
  [libraries]
  folder = ~/libs/something
  ```

  Smie looks for `.h` files in the folder and in `include/`, for libraries in the folder and in `lib/`, and for `pkg-config` files in `lib/pkgconfig/`. It is read when Smie starts.
- If you export a plugin that uses something from such a folder, the path to the folder is written in the plugin. So it works on your computer, but others need the library in one of the usual places, or inside the plugin.
- Look at the license of the library before you give away a plugin with it.

Most libraries give you something that must be given back. Get it in `prepare:`, keep it in `tables:`, and give it back in `close:`:

```
tables:
    SomeLibrary* handle;
prepare:
    tables.handle = some_library_open(sr);
close:
    some_library_close(tables.handle);
    tables.handle = 0;
sample:
    out = tables.handle ? some_library_play(tables.handle,in) : 0.0f;
```

With a `close:` there is one for each module in the graph, and not one for each type. Don't get anything in `init:`, because it runs again each time the sound is reset, and for each new note.
In a synth all notes share the same one, so something that remembers the sound from sample to sample must come after `voices mix`. `gfx:` can't use the tables of a module with a `close:`.
And be careful with what is called in `block:`, `early:` and `sample:`. Reading files, getting memory, or waiting for something can stop the sound.

### Wires with a spectrum (built)

`to_spectrum` splits a sound into frequencies, and `from_spectrum` makes sound of them again. Between them can be as many modules as you like, and the sound is still only late once: 0.05 s, or what you choose in `to_spectrum`. `from_spectrum` follows it.
A pin with the type `spectrum` is a pointer in the C code, a `const fft_spectrum*` from `fft.h`. In most samples it is 0. Four times in the time an fft covers it points at a new one, and then the module has something to do:

```
module softer_top
in spectrum in
out spectrum out
state:
    fft_spectrum made;
sample:
    if (in) {
      s.made.size = in->size;
      for (int i=0; i<=in->size/2; i++) {
        float volume = 1.0f - (float)i / (float)(in->size / 2);
        s.made.re[i] = in->re[i] * volume;
        s.made.im[i] = in->im[i] * volume;
      }
      out = &s.made;
    }
```

- Number `i` is the frequency `i * sr / in->size`. The size is 2048 at 44100 and 48000 Hz, and larger when the sample rate is higher. With 0.0125, 0.025 and 0.1 s it is 512, 1024 and 4096. Always use `in->size`.
- What comes in belongs to another module, and can go to several. Don't change it, make your own.
- Two spectrums that meet in a module must have the same latency. Smie says which ones.
- A module with two inputs can get them in different samples, if one of them was turned on later. `spectrum_morph.mod` keeps a copy of one of them.
- `uses fft` is added by itself.
- A spectrum only goes to a spectrum. It can't be mixed from several voices, so put `from_spectrum` before `voices`, and it can't go in or out of a container that is oversampled. Smie says so.
- Containers can have pins for it. If the container is off and lets the sound through, the spectrum goes through too.
- If a part of the sound goes around, that part isn't late, and comes before the rest. Use the `mix` of `spectrum_smear`, or a `to_spectrum` and `from_spectrum` with nothing between them on that way.

### Instruments that are blown, bowed and shaken (built)

The group *physical* has models of real instruments, most of them after the Synthesis ToolKit (STK) by Perry R. Cook and Gary P. Scavone. They have no gate, but a signal that says how hard you blow, or how fast the bow moves. Use an envelope, from 0 to 1.
Too little gives only air, and too much makes many of them jump to another tone, like the real ones.

| | |
|---|---|
| `bowed_string`, `clarinet`, `saxophone`, `flute`, `bottle`, `brass` | whole instruments. `in` goes into the string or the pipe, so another sound can play them |
| `string_pair` | two strings, plucked at `place`, and a little out of tune with each other. With `buzz` the string gets shorter when it swings one way, like on a sitar |
| `skin` | the skin of a drum, 28 x 28 points that pull at each other. Click in the picture to hit it there. It can be long and narrow, and another sound can shake it |
| `bowed_bar` | a bar, a wine glass or a singing bowl, with a bow or a wet finger, or hit with the gate. `kind` goes from one to the other |
| `whistle` | with a pea in it, that needs some air before it goes around |
| `shaker` | 18 kinds of things that rattle. `gate` shakes it once, and `move` all the time |
| `cymbal` | 24 tones that don't fit together. Hit it, or use a bow |
| `pipe` | where the sound goes and comes back. It can be used in a loop, without a `delay1` |
| `bow`, `reed`, `jet`, `lips` | what makes the pipe or the string sound. They have no tone of their own, except `lips` |

An instrument from parts is a loop: `pipe.out` goes to `reed.back`, and `reed.out` to `pipe.in`, with a breath in `reed.breath`. A pipe with a reed is half a period long (`part` 0.5), and turns the sound upside down (`bounce` below 0).
In the `saxophone` the reed can move along the pipe. Near the middle it is hollow, and near an end it jumps to higher tones. See `examples/instruments/saxophone.graph`.
`examples/instruments/glass.graph` has wine glasses, and `examples/instruments/whistle.graph` is what it says. The FM instruments in STK are graphs here, with two `fm` modules each:
`examples/instruments/epiano.graph` and `examples/instruments/tubes.graph`. Try other numbers for `ratio`.
Put one instrument into another: in `examples/instruments/banjo.graph` the strings shake a skin, and in `examples/instruments/skin.graph` there is a bow on it.
The `skin` uses more of the processor than the others, about as much as ten of them, and more with a high sample rate.

A bow needs to know how the string moves (`string`), and what comes out goes back into it. `cymbal` works like that alone, and a string is two pipes, one on each side of the bow. See `examples/instruments/reeds.graph` and `examples/instruments/cymbal.graph`.
With much pressure and little speed the bow only holds, and nothing is heard.

For your own, write `uses pipe`. What is in it is described at the top of `pipe.h`.

### A voice (built)

| | |
|---|---|
| `vocal_cords` | makes the sound. `breath` is how hard, and `tense` goes from soft and dark to loud and bright. `air` is a whisper. It has its own vibrato, and is never quite in tune, unless `human` is 0 |
| `vocal_tract` | the throat, the mouth and the nose, as a row of 44 short pipes, and 28 for the nose. Each place where the width changes sends some of the sound back, and that is what makes it a vowel |
| `vowel_shape` | where the tongue and the lips are in a (0), e (1), i (2), o (3) and u (4), and what is between them. `move` is for an lfo or an envelope |

Connect `out` and `hiss` from the cords to `in` and `air`. Drag in the picture: the tongue, the lips to the right, and the door to the nose at the top. Closed lips and an open nose is an m, and with the tongue high in front it is an n.
When the tongue almost closes the mouth, there is noise there: sh, and s closer to the teeth. All of it can move while it sounds, and that is how it talks. `size` is the length of the throat: 1 is a grown man, 0.6 a child, and 3 something large.

The vowels are not filters set to numbers from a book. The shapes were found by calculating what each of them sounds like, until the two lowest tones were as in speech. Any other sound can go into the throat too, like a saw or a guitar.
See `examples/instruments/singer.graph`, a choir, and `examples/instruments/mouth.graph`, where you hold a key and drag in the picture.

### Sound that is stretched until it is a cloud (built)

| | |
|---|---|
| `paulstretch` | a sound file, 1 to 10000 times longer. The keys change the pitch and not the length |
| `stretch` | the same for what comes in. It gets later and later, and after `memory` seconds it jumps to what is played now. `hold` keeps what it has |
| `padsynth` | the same kind of cloud, but made from a list of overtones |

They play long pieces that go over in each other, where all the frequencies are there, but not when they were. A short `window` keeps the rhythm, and a long one makes everything soft. The longest is 32768 samples, 0.7 s at 48000 Hz, and shorter when the sample rate is higher.
The first pieces are always short, so a note begins at once. The work is spread over time. They need about a megabyte for each note, and `stretch` 5, so put that one after `voices`.

For your own, write `uses fft clouds`. How to use it is described at the top of `clouds.h`. You fill in the sound, or how loud each frequency is, and it does the rest. See `padsynth.mod`.

### Rooms that change (built)

| | |
|---|---|
| `room` | walls in meters, and a sound with a place in it. All of it can move. Nothing is late, except that it takes time for sound to go through a room |
| `convolution_move` | a recording of a room, or any other sound, where the size, the place in the file and the length can change, and it can go over to another file |
| `convolution_live` | the room is the last seconds of another sound. What the two have in common is heard |
| `convolution` | a room that stays as it is. Use this one when nothing changes: it is not late, and costs less |

In `room`, an echo is as late as its way is long. When a wall moves, the way changes, and the echo gets higher or lower. Wire something slow to `move` (all the walls), `x` or `y`, or to `width`, `depth` and `height`. `slow` is how heavy the walls are: with 0.005 they can follow a fast lfo, and then it is more like fm.

The two others hear what comes in 1536 samples later (0.03 s at 48000 Hz), and a change takes about a quarter of a second to go through all of the room. They can be 4 seconds at 48000 Hz, and shorter when the sample rate is higher. They cost the most of all modules at high sample rates, and need 12 megabytes, so put them after `voices`.

For your own, write `uses fft convolve`. How to use it is described at the top of `convolve.h`. You fill in the other sound, a piece at a time.

### Oscillators from small parts (built)

`saw`, `pulse` and the others are whole oscillators. The groups *phase* and *building blocks* have the parts, for when you want something else:

| | |
|---|---|
| `phasor` | the phase: goes from 0 to 1 and starts over. `step` is how much it moves in one sample |
| `phase_bend`, `phase_curve`, `phase_pinch` | make some of the wave faster and some slower: phase distortion |
| `phase_shift`, `phase_sine` | phase modulation, with any sound, or with a sine that always stays in tune |
| `phase_times`, `phase_sync` | several waves in one: whole numbers, or any number with the last one cut off |
| `phase_mirror`, `phase_reverse` | forwards and backwards, and only backwards |
| `phase_formant` | plays the wave faster and then waits, so the note stays and the tone moves |
| `shape_saw`, `shape_pulse`, `shape_triangle`, `shape_sine` | make a wave from the phase. Your own is one line: `out = ...` with `phase` in it |
| `shape_window` | from 0 to 1 and back. Multiply it with a wave, and it is silent where the phase starts over. Good after `phase_sync` |
| `polyblep` | less aliasing where a wave jumps |
| `polyblamp` | the same for corners, as in a triangle |
| `shape_file` | (in *phase*) the waves in a sound file, played by a phase, so they can be bent, shifted and synced |
| `smooth_jumps` | as `polyblep`, but it finds out by itself how far. For sync |
| `slope`, `integrate`, `one_pole` | the difference from the last sample, the sum of all of them, and the simplest filter |

![seven phase modules, each with a picture of what it does](pictures/phase_modules.png)

The picture on each shows the phase that comes in from left to right, and the one that goes out upwards. They can come after each other in any order, and all but `phase_times` and `phase_reverse` have
`mod`, for an envelope, an lfo or another sound. Many of them are like the ones in the Grid in Bitwig, but made from scratch. `examples/instruments/phases.graph` uses some of them.

A saw is `phasor`, `shape_saw` and `polyblep`, with `phase` to both of the others, and `step` to `polyblep`. It makes the same samples as `saw`.
A pulse jumps twice, so it needs two `polyblep`: one with `jump` 2, and one with `jump` -2 and a `phase_shift` of 1 minus the width in front.

**Sync:** connect `wrap` from one phasor to `sync` on another. It is exact between the samples too. But `polyblep` only knows about jumps of the size you tell it, and with sync the size changes all the time.
Use `smooth_jumps` then, with the wave in `in`, and `wrap` from the same phasor. It measures each jump, and is two samples late. `examples/instruments/sync.graph` does this.
It works for all shapes, also your own, but only where the phase starts over. For the other jump in a pulse, put a `polyblep` before it.

How loud the aliasing below 8 kHz is, compared to the note, for a phasor at 3121 Hz that is synced to 1319 Hz:

| | nothing | `polyblep` | `smooth_jumps` | oversampling, 4 times | `smooth_jumps` and oversampling |
|---|---|---|---|---|---|
| `shape_saw` | -14 dB | -32 dB | -45 dB | -27 dB | -85 dB |
| `shape_sine` | -31 dB | -17 dB | -50 dB | -44 dB | -91 dB |
| `shape_triangle` | -32 dB | -15 dB | -34 dB | -44 dB | -60 dB |

A triangle has corners of its own too. Without sync, `polyblamp` helps with those, one for each corner: at 2637 Hz the aliasing goes from -49 to -88 dB. With sync, use oversampling.

**In your own modules:** write `uses polyblep` and call `polyblep(phase,step)` or `polyblamp(phase,step)`. The comment in `modules/polyblep.h` says how.

**What it costs:** a graph becomes one C function, and a wire is only a variable in it, so there are no calls or buffers between the parts. Measured with 50 saws added together, at 48000 Hz on one cloud machine, in percent of one core for each saw:

| gcc | `saw` | from parts |
|---|---|---|
| `-O1`, while you edit | 0.014 | 0.017 |
| `-O2`, exported | 0.012 | 0.017 |
| `-O3 -march=native` | 0.012 | 0.016 |
| `-O3 -march=native -ffast-math` | 0.007 | 0.013 |

So the parts take up to about twice as long, but it is still very little. Some of it is for sync, which `saw` doesn't have. `-ffast-math` helps the most here, but read about it in `configs/settings.cfg` first.

### The tempo of the song (built)

These names can be used in `block:`, `early:` and `sample:`:

| | |
|---|---|
| `song_beat` | where we are in the song, in quarter notes. It is a `double`, and moves a little for each sample. In `block:` it is where the block begins |
| `song_tempo` | beats per minute |
| `song_playing` | 1 when the song plays, else 0 |

When the song stands still, `song_beat` goes on by itself with the same tempo, so an lfo doesn't stop. It jumps when the DAW jumps. Without a DAW the tempo is 120.
Get everything from `song_beat`, instead of counting for yourself, and it is in time also after a jump. `beat_lfo.mod` is a short example.

In the exported C code there is one more function, `_set_song`, if a module uses one of these. Call it before `_process`.

### Notes and voices (built)

The comment at the top of the file is shown in the list of modules, so say what the module is for in the first words. `group effects` puts it in a group. The ones
that exist are *in and out*, *midi*, *sources*, *filters*, *effects*, *mixing*, *modulation*, *tempo*, *analysis*, *math*, *controls* and *look*, and any other name makes a new one.

A line in the first part of the file says how a module has to do with notes:

| line | |
|---|---|
| `voices start` | this module, and everything after it, runs once for each note that is playing. `notes.mod` is one |
| `voices mix` | the signals from all voices are added together before they come in here. `voices.mod` is one |
| `voices last` | only the note that was played last comes in, and 0 when nothing is playing. For showing things: `history.mod` is one |

Without such a line, a module is in the voices if something it is connected to is. The same `filter.mod` works in both places.
A voice can use something that is outside, like one lfo for all notes. But it can't use something that is made from all the voices, without a `delay1` in between.

A module outside, which has only params out, and no `state:`, `sample:` or `early:`, is made once for each voice if everything it is connected to is in the voices.
So a `knob` module can be turned for one note.

All modules in a voice can use these names in their sections except `init:`. Only one with `voices start` can change `note_pitch`, and outside of the voices they are 0. They are changed once per block, and the block is split where a note begins or ends:

| | |
|---|---|
| `note_key` | 0 to 127, 60 is the C in the middle |
| `note_pitch` | the same, but yours to move, and it is remembered. It begins where the last note was. `notes.mod` uses it for glide |
| `note_velocity` | how hard the key was hit, 0 to 1 |
| `note_release` | how fast it was let go, 0 to 1. 0 until then. 0.5 if the keyboard can't tell |
| `note_gate` | 1 while the key or the pedal is down, then 0 |
| `note_bend` | pitch bend in semitones. With MPE it is for this finger, and what the whole keyboard does is added |
| `note_pressure`, `note_timbre` | 0 to 1. The timbre is where the finger is, from the bottom to the top of the key, and 0 on keyboards that can't tell. See `touch.mod` |

- `midi_controls[n]` is midi controller n, 0 to 1, and -1 until it has been moved. All modules can use it, in the voices or not. `control.mod` makes a param of it.
- `last_note_key`, `last_note_gate`, `last_note_velocity`, `last_note_bend` (semitones) and `last_note_number` (how many there have been) are about the last key, for all modules. They don't need any voices. See `last_note.mod`.
- `last_note_held` is how many keys are down, up to 16. `last_note_keys[i]` and `last_note_velocities[i]` are those keys, in the order they were hit. See `arp.mod`.
- `note_send(channel,key,velocity);` in `sample:` or `block:` starts a note on something else. Channel is 0 to 15. Velocity 0 ends it, and so does the next one: a module has one note
  at a time, or one in each voice. It is also ended when the voice ends, when the container is turned off, and when everything is reset, so nothing is left hanging. See `note_out.mod`.
- `midi_send(status,data1,data2);` sends any other midi message, like 0xb0 + channel for controllers. Not notes, because nobody would remember to end them. See `control_out.mod`.
- `note_send_bend(semitones);`, `note_send_pressure(value);` and `note_send_timbre(value);` change the note that `note_send` has started, and only that one. They go out each time, so call them when
  something is different. A new note begins with no bend.
- When a note begins, all states in its voice are set to zero, and `init:` runs.
- With `plugin mode legato`, a new key while another is down only changes `note_key`. States stay as they are, and `note_gate` stays 1. `mono` starts
  a new voice, and the old one fades out in 5 ms.
- In both, `note_key` goes back to the last key that is still down. Up to 16 keys are remembered.
- A module that uses `note_pitch` must set it in `block:`, or it stays where the last note was. With legato, a note that begins when no key is down, begins on its own key.
- When the key is up, the voice ends. A module that needs more time says `voice_busy = 1;` in `sample:`, as `envelope.mod` does.
- A voice that has to end while it is heard fades out in 5 ms. This happens when there are more notes than voices.
- Everything in a voice takes memory for each voice, also when nobody plays. A `delay` is 256 kB, so it should be after the mix.

On screen, inputs are on top and outputs at the bottom. Signal wires are solid, params are dashed, and a spectrum is thicker and green.

### Knobs and meters on the module (built)

All params get a knob, and the connected ones only show the value, so most modules need nothing extra. To change it:

| in the first part of the file | |
|---|---|
| `in param x face slider` | `knob` (if nothing is said), `slider`, `number`, `switch`, `button`, `list` or `none`. A switch and a button give min or max. A list opens when it is clicked, and shows every step, so it needs `show` |
| `in param x min 1 max 8 show whole` | whole numbers: it snaps to them when it is turned, and has no decimals. min and max must be whole too |
| `in param x max 8 show rounded` | only the text is a whole number. The value is still anything between them |
| `in param x min 1 max 3 show up/down/random` | a name for each step, the lowest first. `false/true` is one too. With three names or more it is a list to choose from, if no `face` is said. A switch and a button have `off/on` if nothing is said |
| `meter level` | shows the state variable `level`, from 0 to 1. It must be declared as `float level;` on its own line in `state:`. In voices, it is the largest of them |

The same can be chosen for one knob on the plugin, without changing the module: right-click it in the panel *Knobs*, and *The values are*. In the graph it is
`knob tune.semitones "Tune" show whole`, and any names can be written there. Then the first line is `smie-graph 10`.

A knob can also have a range of its own, when the module allows much more than you need. The depth of `lfo` goes to 5000, because it can turn the cutoff of a filter, and that is far too much for
vibrato. Right-click the knob in the panel *Knobs*, and *From and to*. In the graph it is `knob slow.depth "Vibrato" range 0 0.25`, and the first line is `smie-graph 17`.

The value is always a float in the code. Only what is turned or typed snaps, also from the host. What comes through a wire can still be anything, so a
module that needs a whole number rounds it itself, like `arp.mod`. In exported plugins the host gets the names and steps too. A param with `scale log` can be `whole`, but not have names.

The module decides what a meter means: `meter.mod` has a peak that falls, in dB, and `envelope.mod` shows its value. Reading it costs nothing in the module, and exported code has no trace of it.

**The main knobs.** A module with many knobs can say which ones matter most, with a line before the first section: `main ring bright hard`. Then K goes from all the knobs to only these, and then to none, so the module gets smaller in the graph.
The others are still in the inspector, and still have their pins. In a module without that line, K only shows and hides.

`show <node>` in the graph file means that they are shown, together with what `gfx:` draws. `show <node> knobs` and `show <node> picture` show only one of them. `show <node> main` is the main knobs, and then the first line is `smie-graph 15`.

### Modules that draw (built)

A module with a `gfx:` section has a picture, in the graph and on the front of the plugin. `size` in the first part of the file says how large it is to begin with,
from 10 to 2000 each way. It can be made larger or smaller on the front, so use `gfx_w` and `gfx_h`, and not fixed numbers.

```
module level_picture
group look
in signal in
size 100 40
state:
    float loud;
sample:
    s.loud += 0.001f * (fabsf(in) - s.loud);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_accent,1.0f);
    gfx_rect(0,0,gfx_w * s.loud,gfx_h);
```

It is run by the window, not by the sound. So it can look at the state (`s.name`), the params and `sr`, but not change them, and it can't see the signals:
keep what you need in the state, as `scope.mod` does. It may take its time, but the sound can change the state while it draws.
In a voice, it shows the note that was played last.

| | |
|---|---|
| `gfx_w`, `gfx_h` | how large the picture is. 0,0 is the upper left corner |
| `gfx_theme(which, alpha)` | a color that fits the rest: `gfx_back`, `gfx_dim`, `gfx_bright`, `gfx_accent`, `gfx_second` or `gfx_track`. alpha is 0 to 1. The colors are in `[front]` in the files in `themes/`. `gfx_track` is the color of the track in the DAW, or `gfx_accent` when the DAW doesn't tell |
| `gfx_color(r, g, b, a)` | any color, from 0 to 1 |
| `gfx_width(size)` | how thick the lines are |
| `gfx_line(x1, y1, x2, y2)` | |
| `gfx_rect(x, y, w, h)`, `gfx_frame(x, y, w, h)` | filled, and only the edge |
| `gfx_disc(x, y, radius)`, `gfx_circle(x, y, radius)` | filled, and only the edge |
| `gfx_arc(x, y, radius, from, until)` | angles in radians. 0 is to the right, and it goes clockwise |
| `gfx_text(x, y, size, align, "text")` | align: -1 begins at x, 0 has x in the middle, 1 ends at x |
| `gfx_number(x, y, size, align, value, decimals)` | |
| `gfx_begin()`, `gfx_move(x, y)`, `gfx_to(x, y)`, `gfx_stroke()`, `gfx_fill()` | your own shapes: begin, go to the first point, lines to the others, and then draw the line or fill it |

There are more of these, for light, movement and pictures. A new color ends a gradient, and `gfx_pop` ends all the rest:

| | |
|---|---|
| `gfx_time` | in seconds, for things that move by themselves |
| `gfx_curve(x1, y1, x2, y2, x, y)`, `gfx_close()`, `gfx_hole()` | more for your own shapes: a curve to x,y that is pulled towards the two other points, a line back to where it began, and "what I just closed is a hole" |
| `gfx_ends(round)` | 1 = lines have round ends and corners |
| `gfx_push()`, `gfx_pop()` | remember the color and all the settings, and go back to them. As many as 12 inside each other |
| `gfx_shift(x, y)`, `gfx_turn(angle)`, `gfx_scale(x, y)` | everything after is moved, turned around 0,0, or has another size. To turn something around its middle: shift to the middle, turn, and draw it around 0,0 |
| `gfx_clip(x, y, w, h)` | only draw inside of this |
| `gfx_alpha(amount)` | everything after is see-through. 1 is not at all |
| `gfx_add(on)` | 1 = the light is added to what is there, so colors that overlap get brighter |
| `gfx_fade(x1, y1, x2, y2)` | a gradient, for what is filled and for lines: from the color before the last one, to the last one |
| `gfx_fade_round(x, y, from, until)` | the same, from the middle and out. from and until are how far away it begins and ends |
| `gfx_fade_box(x, y, w, h, radius, soft)` | the same, from the inside of a box and out. For shadows |
| `gfx_text_width(size, "text")` | |
| `gfx_pixels(list, across, down, x, y, w, h, smooth)` | your own pixels, up to 2048 each way. list is `unsigned int[across * down]`. smooth: 0 = you see the squares |
| `gfx_pixel(r, g, b, a)` | one of them |

```
gfx:
    gfx_theme(gfx_accent,1.0f);
    gfx_theme(gfx_back,1.0f);
    gfx_fade(0,0,0,gfx_h);                      // from accent at the top, to back at the bottom
    gfx_rect(0,0,gfx_w,gfx_h);
```

**Pictures.** `picture face = cat.png` before the first section says that the module draws a .png or .jpg file. It can be beside the module, or in `pictures/`. The one who uses the module can choose another file in the inspector, or with the right button on the front.
With only `picture face`, there is none before somebody chooses one.

| | |
|---|---|
| `gfx_picture(face, x, y, w, h)` | all of it |
| `gfx_picture_part(face, part_x, part_y, part_w, part_h, x, y, w, h)` | a part of it, in pixels, so many small pictures can be in one file |
| `gfx_picture_frame(face, frame, frames, x, y, w, h)` | one of several frames, below each other or beside each other, as in files with knobs |
| `gfx_picture_colored(face, x, y, w, h)` | in the last color. A white picture gets exactly that color |
| `gfx_picture_w(face)`, `gfx_picture_h(face)` | the size in pixels. 0 if there is none |

In exported plugins the pictures are inside the plugin. `picture.mod` shows a picture that can be turned and played as a film, and is a good one to copy.

**The unit gfx.** `uses gfx` gives more than 40 functions more: boxes with round corners, stars, arrows and cables, waves and bars from a list, glow and shadows, colors from a number, knobs, sliders, meters, lamps and a keyboard, lines in 3d, and
some math (`gfx_mix`, `gfx_limit`, `gfx_noise`). All of them are in the comment at the top of `modules/gfx.h`, and the module `gallery` shows them: click in it for the next page. `needle`, `plasma` and `waterfall` use them for something,
and `examples/other/show.graph` has all three.

```
uses gfx
...
gfx:
    gfx_theme(gfx_accent,1.0f);
    gfx_knob(gfx_w * 0.5f,gfx_h * 0.5f,30,value);
    gfx_glow(gfx_w * 0.5f,gfx_h * 0.5f,60);
```

### Your own functions for drawing

A function in `include:`, or in a unit, can draw too. Let its first argument be `const gfx_canvas* gfx`. Then `gfx_line` and all the others work in it, and `gfx:` calls it with `gfx`:

```
include:
    static void cross(const gfx_canvas* gfx, float x, float y, float size) {
      gfx_line(x - size,y - size,x + size,y + size);
      gfx_line(x - size,y + size,x + size,y - size);
    }
gfx:
    cross(gfx,20,20,8);
```

**Your own knobs:** `face gfx` on a param means that the picture is the knob. Dragging the picture turns it. `dial.mod` is an example to copy.

`gfx`, and names that begin with `gfx_`, can't be used for your own things.

### The mouse in the picture (built)

With a `mouse:` section the clicks in the picture go to the module, so it can be a widget of your own: a step sequencer, a pad with two directions, a curve to draw. It can change the module's own params, by giving them a new value,
and its lists of values. Here is a row of switches:

```
module switches
group look
values on 8 = 0 min 0 max 1
out signal out
size 160 24
sample:
    out = on[(int)song_beat & 7];
gfx:
    for (int i=0; i<8; i++) {
      gfx_theme((on[i] > 0.5f) ? gfx_accent : gfx_dim,1.0f);
      gfx_rect(gfx_w / 8.0f * (float)i + 1.0f,1,gfx_w / 8.0f - 2.0f,gfx_h - 2.0f);
    }
mouse:
    int i = (int)(mouse_x / gfx_w * 8.0f);
    if ((i >= 0) && (i < 8)) {
      if (mouse_begin) mouse_keep[0] = 1.0f - on[i];
      if (mouse_down) on[i] = mouse_keep[0];
    }
```

`values name count = 0 min 0 max 1` before the first section is a list of 1 to 1024 numbers. They are read as `name[i]` in all the sections with params, and changed in `mouse:`. They aren't knobs or pins, and the DAW can't automate them. But they are saved:
in the graph as `values line note 0 0 12` (then the first line is `smie-graph 14`), and in the project when it is an exported plugin. Presets don't have them, so another preset leaves what is drawn as it is.
Numbers at the end that are as the module says are left out of the file.

The code runs when the left button is pressed, each time the mouse moves while it is held, when it is released, at a double-click, and for the wheel. Not when the mouse only moves over it. All of it from the button is pressed until it is released is one undo step.

| | |
|---|---|
| `mouse_x`, `mouse_y` | where the mouse is. It can be outside of the picture while the button is held, also below 0 |
| `mouse_begin`, `mouse_end`, `mouse_twice` | 1 when the button was just pressed, just released, or it is a double-click. The button has been pressed before a double-click is known, so `mouse_begin` comes first |
| `mouse_down` | 1 while the button is held |
| `mouse_start_x`, `mouse_start_y` | where it was pressed |
| `mouse_move_x`, `mouse_move_y` | how far it has moved since last time. A fast mouse jumps, so fill in what is between, as `sequencer.mod` does |
| `mouse_wheel` | how far the wheel was turned, up is more than 0. In the graph the wheel zooms, unless the module uses this |
| `mouse_shift`, `mouse_ctrl` | 1 while the key is held |
| `mouse_keep[0]` to `mouse_keep[7]` | your own, from the button is pressed until it is released. They are 0 at first |
| `gfx_w`, `gfx_h` | how large the picture is |

`gfx:` can use `mouse_x`, `mouse_y`, `mouse_over` and `mouse_down` too, to show what is under the mouse, and `mouse_keep`, to show what is dragged. It is 0 when the button isn't held.

- Values outside of min and max are moved inside.
- A param that a wire decides can't be changed, and in an exported plugin and on the front, a param must be a knob on the plugin. Lists always work.
- `mouse:` can look at the state, but not change it, just like `gfx:`. Change a param or a list, and let `sample:` do the rest.
- `mouse`, and names that begin with `mouse_`, can't be used for your own things.

For a line or a dot that is dragged, see `compressor.mod`: a function in `include:` says what is at a place, `mouse:` remembers it in `mouse_keep[0]` when the button is pressed, and `gfx:` makes it brighter.
`sequencer.mod` and `drum_grid.mod` are examples to copy, and `examples/other/groove.graph` uses both.

### Widgets for your own modules

The unit `widgets` has the drawing and the mouse for some things to drag. The sound is yours. Here is a tremolo where you draw the shape of it:

```
module my_tremolo
group effects
uses gfx widgets
values shape_x 16 = 0 min 0 max 1
values shape_y 16 = 0 min 0 max 1
values bend 16 = 0 min -1 max 1
values points 1 = 0 min 0 max 16
in signal in
in param beats = 1 min 0.125 max 8
out signal out
size 200 100
state:
    float now;
sample:
    const double place = song_beat / beats;
    s.now = (float)(place - floor(place));
    out = in * widget_curve(shape_x,shape_y,bend,points[0],0,s.now);
gfx:
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? widget_curve_at(shape_x,shape_y,bend,points[0],0,mouse_x,mouse_y,0,0,gfx_w,gfx_h) : 0;
    widget_grid(gfx,0,0,gfx_w,gfx_h,8,4);
    widget_curve_draw(gfx,shape_x,shape_y,bend,points[0],0,s.now,hot,0,0,gfx_w,gfx_h);
mouse:
    float count = points[0];
    if (widget_curve_mouse(shape_x,shape_y,bend,&count,0,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_twice,mouse_shift,0,0,gfx_w,gfx_h)) points[0] = count;
```

The others work in the same way: one function draws, one says what the mouse is over, and one is for the mouse. All of them are at the top of `modules/widgets.h`, and `xy_pad.mod`, `range.mod`, `bend.mod` and `curve_points.mod` are
short examples to copy. Bands to drag, like in a multiband compressor, are in a unit of their own, `crossover`, because the sound is in it too: `band_levels.mod` is the shortest one that uses it. The colors are from the theme, so a widget on the front looks like the box it is in.

## Containers (built)

A container is a node with other nodes in it. In the graph file (then the first line is `smie-graph 2`):

```
node tone container 100 200                                       # like a module, but the type is container
pin  tone in param freq = 110 min 20 max 10000 unit Hz scale log  # the same words as in a .mod file
pin  tone out signal out
node saw1 saw 0 0 tone                                            # the last word is the container it is in
set  tone.freq 220
wire tone.freq saw1.freq                                          # on the inside
wire saw1.out tone.out
wire tone.out out.left                                            # on the outside
knob tone.freq "Pitch"
```

- Names are unique in the whole graph, also inside containers. So a module keeps its name, its state and its knobs when it is put in a container.
- Wires can't go through the wall, only through pins. A pin is seen from both sides.
- Containers are gone before the code is made: wires are connected directly, and cost nothing. Only a param with nothing connected on the outside becomes
  a small piece of code, that hands its value out to the modules inside.
- Notes and voices work as if the container wasn't there.
- `oversample tone 4` after the pins makes everything in it run 2, 4 or 8 times for each sample, and `sr` is that much higher in those modules. Params, and modules that only have a `block:` section, still run once per block.
  `notes`, `voices` and the modules that go in and out of the plugin are never faster, also when they are inside. A signal can't go out of the container and back in again, unless it is through a param. Then the first line is `smie-graph 4`.
- `switch tone silent` after the pins makes the param pin `on` turn it off, when it is 0.5 or less. Then the `sample:` sections of everything inside don't run, but the `block:` sections do.
  With `switch tone pass` the first signal in goes to the first signal out while it is off, the second to the second, and so on. It fades in 5 ms, and then what is inside is cleared.
  `notes` and `voices` are never turned off. Without a param pin called `on` it is always on. The first line is `smie-graph 5`.
- `containers/<name>.graph` is a normal graph file with one container in it. It is copied into the graph when it is used.
- Graphs without containers are still `smie-graph 1`, and older versions can read them.

## Graph file (built)

`file bell sound "bell.wav"` is the sound file of a module: the node, the name in the module, and where it is.

```
smie-graph 1
plugin name    "My Filter"
plugin id      "audio.skei.myfilter"
plugin vendor  "skei.audio"
plugin version "1.0.0"
plugin type    effect              # effect or generator. with notes, and without audio_in, it is always an instrument
plugin voices  8                   # how many notes at the same time, 1 to 64. only used if there are notes
plugin theme   warm                # the colors of the front, a file in themes/. not there = the ordinary ones. needs smie-graph 6
plugin mode    poly                # poly, mono (one note at a time) or legato (one, and it goes on while a key is down)

node in   audio_in  0 0            # name, module, position on screen
node lp   onepole   0 80
node out  audio_out 0 160
set  lp.cutoff 500
wire in.left lp.in
wire lp.out out.left               # right follows left when it isn't connected
knob lp.cutoff "Cutoff"            # a parameter in the finished plugin
```

- The order of the `knob` lines is the parameter order. Add new ones at the end, or old projects get wrong values.
- Never change `plugin id` after you have used the plugin in a song.
- `preset "Low" lp.cutoff 200` is the knobs under a name, one line for each preset, after the `knob` lines. A knob that isn't in the line stays as it is when the preset is chosen.
  The DAW finds a preset by its name, and shows them in this order. `smie-graph 12` means that there are presets.
- `smie-graph 18` means that a knob is a list on the front.
- `smie-graph 17` means that a knob has its own range.
- `smie-graph 15` means that a module only shows its main knobs.
- `smie-graph 14` means that there are lists of values.
- `smie-graph 11` means that a box on the front has its own theme.
- `smie-graph 10` means that a knob, or a pin on a container, uses `show`.
- `smie-graph 2` means that there are containers, and `smie-graph 3` that the front has been changed. Smie writes the lowest number that is enough.
- A *node* here is what the screen will call a module. The files need a word for each: a module is the `.mod`
  file, a node is one use of it.

### The front (built)

```
front size 700 460
front text "Smie Pad" 20 10 300 34 26                 # x, y, width, height, size of the letters
front box  "Filter" 250 170 220 120                   # a frame, with a title
front box  "Space" 410 300 190 125 light              # with other colors, a file in themes/. needs smie-graph 11
front view wave 20 55 210 100                         # the picture from the module wave
front knob filter.cutoff 255 194 70 90
front presets 480 14 200 26                           # where the presets are chosen. needs smie-graph 12
front knob room.mix 420 386 170 34 slider             # knob if nothing is said, or slider, number, switch, button, list (needs smie-graph 18)
```

What is inside a box has the colors of the box: the smallest one around the middle of it that has any. A box without a name of a theme is as what is
around it. In the panel Front, turn on *Edit*, choose a box, and click *Colors*. An exported plugin has the colors in it, and doesn't need the files.

Without any `front` lines, the front is made from the knobs each time (`src/graph/smie_front_layout.h`). In Smie, the places are kept in the knobs and
the nodes, so they follow when something gets a new name, is put in a container, or is removed.

### Containers

A container is a module whose content is a graph, with *inlet* and *outlet* modules as its pins. Code generation
flattens it. A container saved to a file is a macro, and can be used like any `.mod`. The top-level *plugin* or
*app* module from the brainstorm is a container that also holds name, id, vendor, ports and parameters.

### Loops (built)

A loop is only allowed through a module with an `early:` section: `delay1` (one sample) or `delay`. Their outputs are
computed from what they remember, before anything else runs, so nothing has to wait for them. Other loops are refused
with a message that names the modules. In the window you get a menu instead, when you connect the last wire: *Loop through delay1* or *Loop through delay* puts one in for you.

## Generated code (built)

Plain C99, one `.c` and one `.h` file. For a plugin called "Smie Echo" everything starts with `smie_echo`:

```c
size_t smie_echo_size(void);
void   smie_echo_init(smie_echo* self, float sample_rate);
void   smie_echo_reset(smie_echo* self);
void   smie_echo_process(smie_echo* self, const float* const* inputs, float* const* outputs, int frames);

const smie_echo_knob* smie_echo_get_knob(int index);   // name, unit, min, max, default
void   smie_echo_set_value(smie_echo* self, int index, float value);
float  smie_echo_get_value(const smie_echo* self, int index);
```

With notes in the graph, there are more:

```c
void smie_synth_note_on(smie_synth* self, int id, int channel, int key, float velocity);
void smie_synth_note_off(smie_synth* self, int id, int channel, int key);      // -1 = all
void smie_synth_note_release(smie_synth* self, int id, int channel, int key, float velocity);  // the same, with how fast the key was let go
void smie_synth_note_change(smie_synth* self, int id, int channel, int key, int what, float value);
void smie_synth_note_knob(smie_synth* self, int id, int channel, int key, int index, float amount);
int  smie_synth_note_ended(smie_synth* self, int* id, int* channel, int* key);
void smie_synth_midi(smie_synth* self, int status, int data1, int data2);
```

Call them between two calls to `process`, where the note is. `midi` takes the three bytes of a MIDI message, and is enough for most uses.

- `id` is your own number for the note, or -1. With it, two notes on the same key are not mixed up.
- `note_knob` turns a knob for one note. 1 is the whole way from the bottom to the top, and it is added to where the knob is. It works for knobs with
  `per_note` = 1 in the table, and it is gone when the note ends. Knobs with `is_log` = 1 multiply instead, so half the way is as many octaves everywhere.
- `note_ended` returns 1 for each note that isn't heard any more, and then 0. Hosts want to know. If you don't, never call it.

The code for this is the same for all graphs, and is in `src/graph/smie_notes.h`.

A graph without voices, but with `control` or `last_note`, has only `note_on`, `note_off`, `note_release` and `midi`. When something is sent, there is also `get_sent`:

```c
int time, status, data1, data2;
while (smie_chords_get_sent(self,&time,&status,&data1,&data2)) { ... }     // after each process
```

`status`, `data1` and `data2` are a midi message, but a status from 256 is a change in one note, which midi has nothing for. 256 is bend, 512 is pressure and 768 is timbre, plus the channel.
`data1` is the key, and `data2` is the value times 10000. Leave them out if you can't use them.

It is in `src/graph/smie_midi.h`.

Names inside come from the graph. This is also the whole interface to the outside world: Smie, the exported plugin and
other people's projects all call the same functions. It never allocates memory, and input and output may be the same buffer.

`inputs` is left and right. If there is a `side_in` in the graph it is four buffers: the last two are the left and right of the sidechain, and all four must be there.

`outputs` is left and right. With `extra_out` in the graph there are more, two for each, and `smie_pad_num_outputs` says how many. All of them must be there.
Modules write to them with `more_out_left[n]` and `more_out_right[n]`, where 0 is output 2, and 6 is output 8. Add to what is there with `+=`, as in `extra_out.mod`.
If nothing can change `number` on `extra_out`, the code has only the outputs up to the highest number. Otherwise it has all 8. A module of your own with `more_out_` should have
a param called `number` that works the same way, or there will always be 8.

Turn on flush-to-zero in the audio thread (`_mm_setcsr(_mm_getcsr() | 0x8040)` on x86). Exported plugins do it already.
Without it, extremely quiet sound (denormals) made the echo example about 8 times slower.

**Why C and not C++ for snippets?** C compiles fast, and is the easiest to use in other projects. It also compiles
as part of a C++ project. The plugin around it is C++ (SA_Toolkit2), compiled by gcc or clang.

If something in the graph draws, there are these too. Otherwise they are not in the code:

```c
enum { smie_pad_num_views = 3 };
const smie_pad_view* smie_pad_get_view(int index);     // name, width, height
void smie_pad_draw_view(const smie_pad* self, int index, const smie_pad_canvas* gfx, float gfx_w, float gfx_h);
```

`smie_pad_canvas` is a list of functions that you fill in: color, theme, width, begin, move, to, stroke, fill, text, and some more for light, movement and pictures. So the pictures can be drawn with whatever you use. The comments in the `.h` file say what
each one does, and the ones that the modules in the graph don't use can be 0. It also says where the mouse is, and what the time is, and 0 is fine for them too.

If a module draws pictures from files, `smie_pad_get_picture(which)` gives the name of the file, and the files are in the folder `pictures`, beside the code.

Modules with `mouse:` add `smie_groove_mouse_view`, where you say what the mouse did, and it calls two functions of yours for each param and value that should change. Modules with lists add `smie_groove_get_list`, `smie_groove_get_list_values`
and `smie_groove_set_list`. The comments in the `.h` file say more. The lists aren't knobs, so remember to save them.

### While editing (built)

The live code is the same, with two additions: `#line` points errors at the `.mod` files, and some tables, `patch_params`, `patch_lists` and `patch_states`,
say where the values and states are in the struct. Smie writes values straight into it, and copies states
to the next version. A state is only copied if the module has the same name, the same type and the same `state:` section.

`gcc -O1` makes a `.so` in a temporary folder. It is loaded, and deleted at once.

### More languages

A compiler extension says which languages it takes. The border between languages is a C function call:

- modules in C are merged into one function, and optimized together
- a module in another language becomes its own function with the same three calls (size, init, process)
- interpreted languages (Lua, JavaScript) fit params and events. Not the audio thread, unless we accept the risk

An export that contains such a module needs that language's compiler, or for Lua its runtime. The exporter says so
before it starts.

## Export (CLAP and C source are built)

| target | output | needs |
|---|---|---|
| C source | `name.c`, `name.h` | any C compiler |
| plugin source | the above + `plugin.cpp` + `build.sh` + `vst3/` | gcc or clang, SA_Toolkit2 headers |
| plugin binary | `.clap`, `.vst3` | the same, run for you |
| standalone app | executable | the same |

`plugin.cpp` is filled in from a template (SA_Toolkit2 has one), with descriptor, ports and one parameter per
exposed param. The user gets a folder that builds with one command, like Faust's architecture files.
The template is replaceable, so "whatever we want" is another template.

The exported plugin contains nothing from Smie except the generated code, and what the window and the sound files need. It needs the [libraries](#libraries-built) your modules ask for, if any. It also uses the system libraries SA_Toolkit2 links to
(X11, xcb, GL) for the window with the front. `GUI=0 ./build.sh` in the export folder makes the plugin without a window and without those libraries, and then
the host shows its own knobs. The code for the window is in `front/`, `core/` and `app/` in the same folder.

When a module uses sound files, the C code has `<name>_init_with_files` too. It is the same as `<name>_init`, but with other sounds than the ones that are built in.
The plugin uses it for what is chosen with the right button.

### VST3

The exported library is a CLAP plugin and a VST3 plugin at the same time, so `name.clap` and `name.vst3/Contents/x86_64-linux/name.so` are the same file.
`vst3/smie_vst3.h` finds the CLAP plugin in the library, and translates between the host and that. It can be used in other CLAP plugins too:
include it at the end of the `.cpp` file that has `clap_entry`. No other files are needed than `vst3_c_api.h` and the CLAP headers. Only for Linux so far.

The id in the DAW is made from the `plugin id` in the graph. The version, name and vendor can change, the id can't.

### Parameters: live plugin and exported plugin

An exported plugin has a fixed list, so each parameter is a real one. Inside Smie-as-a-plugin the list changes as
you edit, and hosts don't like that. So the live plugin always has 32, and the first ones follow the `knob` lines in the graph (built).

### Licenses

- SA_Toolkit2 is MIT, so exported plugins may be closed or open.
- Fonts, NanoVG and other parts have licenses that must follow the plugin when you give it away. They are all in
  `licenses.txt`, which is written in the export folder. None of them are GPL.
- gcc is GPL, but Smie only runs it as a program, and what it makes is yours.
- The VST3 SDK is [MIT since 3.8](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License).
  Smie uses only `vst3_c_api.h`, which has a BSD license. 
  The headers in SA_Toolkit2 are older, with another license, and are not used.
