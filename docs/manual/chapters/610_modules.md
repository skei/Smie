@part Extending Smie
@intro Modules, units and extensions of your own. Here you write C. Not much, and Smie tells you when something is wrong. If you have never programmed, begin with [[First steps]], change a number in a module, and go on from there. That is how most of us began.

# Writing modules

## The way it works

{^module!writing one}{^editor}A module is a text file, and Smie has an editor for it, in the tab beside the graph.

- **New module** (Ctrl+M) starts with a small one that works. Type its name, change the code, and save with Ctrl+S. Then it is in the list, and a file in `modules/`.
- **Edit module** opens the selected one. So does Enter, a double-click on it, or the right button in the list. When you save, you hear the change at once.
- **Make a variant** makes a copy with another name. The best way to begin.
- **Edit the units it uses** opens the C files that the module shares with others.
- **Mistakes** mark the line, and say what is wrong. The old version keeps playing. Click a red message to go to the place.
- **Find** is Ctrl+F, and F3 finds the next one. Tab and Shift+Tab move the marked lines. Ctrl+W closes a text.
- **Text you haven't saved** is kept, and comes back when you open the file again, also after a crash.
- **Other editors** work too. Smie notices when a file is changed. So VS Code, vim or nano on one side, and Smie playing on the other, is a fine way to work.

![The code of a module, beside the graph it is used in](windows/editor.png)

## Five small ones

{^module!examples}Read these in order, and you know most of it.

**1. The smallest.** What comes in, half as loud:

```
module half
in signal in
out signal out
sample:
    out = in * 0.5f;
```

**2. With a knob.** `smooth` takes away the clicks when it is turned:

```
module half_or_not
in signal in
in param amount = 0.5 min 0 max 1 smooth 0.01
out signal out
sample:
    out = in * amount;
```

**3. With memory.** What it remembers is in `state:`, and is called `s.` and the name. This is a filter, and it is really just "go a little of the way towards what comes in":

```
module soft
in signal in
in param cutoff = 1000 min 20 max 20000 unit Hz scale log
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

`block:` runs once for each small piece of time, and `sample:` for each sample. `expf` is slow, and the cutoff doesn't change that often, so it is in `block:`.

**4. With time.** A tremolo that follows the song:

```
module beat_tremolo
group effects
in signal in
in param beats = 0.5 min 0.0625 max 4
in param depth = 0.8
out signal out
sample:
    float phase = (float)fmod(song_beat / beats,1.0);
    out = in * (1.0f - depth * phase);
```

**5. With a picture.** Draws how loud it is:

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

## How to think

{^module!advice}

- **One module, one thing.** Two small ones can be combined in many ways. A wire between them costs nothing.
- **Use `float`, and write `0.5f`.** Without the `f` it is a `double`, and slower. For a phase that runs for hours, or `song_beat`, use `double`.
- **Do slow things in `block:`**: `sinf`, `expf`, `powf` and `tanf` of params. In `sample:` they are fine too if you need them, but count how many there are.
- **Think of what happens at the edges.** Divide by something that can be 0? A frequency above half of the sample rate? A knob at the very bottom?
- **Use `sr`**, and never 44100. In a container with oversampling, `sr` is higher, and then everything works by itself.
- **Don't wait for anything** in `sample:`, `block:` or `early:`. No files, no `malloc`, no `printf`. If it takes too long once, there is a hole in the sound.
- **Stay inside your arrays.** `buffer[pos & 1023]` with a size of 1024 can never be wrong. Writing outside can take the DAW with it, much later, and somewhere else.
- **Begin the file with a comment** that says what it is for, in the first words. It is shown in the list, the search reads it, and it is in the line at the bottom when someone points at the module. Write a comment after each pin that isn't obvious.
- **Look at others.** Everything that comes with Smie is there to be copied from: `filter` for a filter, `delay` for a buffer, `saw` for an oscillator, `compressor` for a picture with dots, `sequencer` for a list you draw.

# Module reference

{^module!reference}{^.mod}All that can be in a `.mod` file. The names you can use in the code are in [[Names you can use in the code]].

!include docs/modules.md | Module file | 0 | only

# Pictures and the mouse

!include docs/modules.md | Knobs and meters on the module | 0

## Modules that draw

!include docs/modules.md | Modules that draw

## Your own functions for drawing

!include docs/modules.md | Your own functions for drawing

## The mouse in the picture

!include docs/modules.md | The mouse in the picture

## Widgets for your own modules

!include docs/modules.md | Widgets for your own modules

# Notes, time and spectrum in modules

## The tempo of the song

!include docs/modules.md | The tempo of the song

## Notes and voices, in the code

!include docs/modules.md | Notes and voices

## Wires with a spectrum

!include docs/modules.md | Wires with a spectrum

## Wires with a picture

!include docs/modules.md | Wires with a picture

## Wires with values

!include docs/modules.md | Wires with values

## Wires of your own

{^wires!of your own}
!include docs/modules.md | Wires of your own

## Wires with partials

!include docs/modules.md | Wires with partials

## Models of instruments

!include docs/modules.md | Instruments that are blown, bowed and shaken

## Voices of people

!include docs/modules.md | A voice

## Clouds

!include docs/modules.md | Sound that is stretched until it is a cloud

## Rooms

!include docs/modules.md | Rooms that change

## Oscillators from small parts

!include docs/modules.md | Oscillators from small parts
