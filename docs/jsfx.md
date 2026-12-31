# Scripts from Reaper (JSFX)

`tools/jsfx_to_mod.py` reads a JSFX script and writes a Smie module in C. It is meant as a beginning: often it works at once, and what is left to do by hand is written at the top of the module.

    python3 tools/jsfx_to_mod.py ~/jsfx/fx_mydelay --out ~/smie/modules

Smie finds them if that is your own folder for modules (`[folders]` in `configs/settings.cfg`). Without `--out` they go to `modules/` in the Smie folder. It takes many scripts at once, and doesn't write over a module that is there already, unless you say `--force`.

| | |
|---|---|
| `--out folder` | where the modules go |
| `--name name` | another name for the module |
| `--group name` | where it is in the module list. "from reaper" if you don't say anything |
| `--memory 100000` | how many numbers there is room for in the memory, if the guess is wrong |
| `--size 320x200` | how many points there are in the picture |
| `--force` | writes over a module that is there |

## What becomes what

| in the script | in the module |
|---|---|
| `slider1:0.5<0,1>mix` | `in param mix = 0.5 min 0 max 1`. A slider with names becomes a list with names |
| `@init` | `init:` |
| `@slider` | the beginning of `block:`, when a knob has moved |
| `@block` | `block:`. It runs more often than in Reaper, for 64 samples or less at a time |
| `@sample` | `sample:`, with `spl0` and `spl1` as left and right |
| `@gfx` | `gfx:`, with a screen of points that is made larger. `mouse_x`, `mouse_y` and `mouse_cap` work |
| `midirecv`, `midisend` | the notes and controls that Smie gives to modules. A note that is sent out ends with the velocity 64 |
| `x[10]`, `memset`, `memcpy` | one list with numbers in the state of the module |
| `tempo`, `beat_position`, `play_state` | what the song does |
| the keys 1 to 0 (`trigger`) | a knob, `number_key` |

Variables that are only used in one place become ordinary variables in C, and the comments are kept. All numbers are still `double`, as in the script.

## What it doesn't do

- `@serialize`: what is in the memory isn't saved with the song. The knobs are
- `gmem` and `reg00`, which scripts used to talk to each other, are only for the module itself
- Files, `fft`, and the newer things in JSFX, like functions made in the script, and texts for anything but drawing
- Only the left mouse button works in the pictures
- It guesses how much memory a script needs by running the beginning of it. If a delay stops too early, use `--memory`
- A slider that the script moves by itself moves inside, but the knob stays

It says so when it meets one of them.

## What to do afterwards

Turn one large module into some small ones, if it is an effect with many parts. Smie already has filters, envelopes and delays, and a small module with only the odd part of the script can be connected to anything. `raytracer`, `phonemes` and `lorenz` were made in that way, by hand, from Tor-Helge Skei's scripts from 2009.

If you didn't write the script, look for what its author says about using it before you give the module to others.
