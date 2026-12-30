# When something goes wrong

{^problems}{^troubleshooting}First: the panel *Messages*. Smie says most of what it knows there. If it was started from a terminal, there may be more in the terminal.

And run this in the Smie folder. It says what kind of machine you have, and finds the most common things that are missing:

    bash info.sh

{^info.sh}Paste what it writes when you ask somebody for help. There are no names of you or your folders in it.

## It doesn't start

| what you see | what to do |
|---|---|
| `error while loading shared libraries: libxcb-cursor.so.0` (or another one) | a library is missing. `bash install.sh` says what the package is called on your Linux |
| `version 'GLIBC_2.38' not found` | {^glibc!not found}it was built on a newer Linux than yours. Build it yourself, see [[Building Smie]], or use the zip from the releases page |
| a window that is black or white | the graphics driver. Smie needs OpenGL 3.2. Try `LIBGL_ALWAYS_SOFTWARE=1 build/smie`: if that works, the driver is the problem |
| *jack or pipewire isn't running* | {^JACK!not running}Smie works, but without sound. With PipeWire, the package `pipewire-jack` is needed |
| nothing at all | start it in a terminal, and read what it says |

## There is no sound

{^no sound}Follow the sound, from the end and back:

1. Is there an `audio_out`, with a wire in it? Often only *left* has one.
2. Is there a red message? Then it is the *last version that worked* you hear, or nothing.
3. Put a `scope` or a `meter` on the wires, one by one. Where does it stop?
4. A synthesizer needs notes. Is the track armed in the DAW? Does the panel *Keys* show the notes?
5. An `envelope` needs a `gate`. Without a wire it is 0, and it never opens.
6. A knob at zero. Look at `gain`, `mix` and `volume`.
7. Smie on its own: the menu *Sound*, and where the output goes.

## There is a sound, but it is bad

| what you hear | what it often is |
|---|---|
| crackling, all the time | {^crackling}the machine can't keep up. Larger blocks in the DAW, fewer voices, and no more oversampling than you need. Look at what DSP costs in the DAW |
| clicks when a knob is turned | the param has no `smooth`. Put a `smooth` module after it |
| clicks when a note begins or ends | the envelope is too quick: try 0.002 to 0.005 s. Or the oscillator begins at a place that isn't 0 |
| ugly high tones, that go down when you play up | {^aliasing!what to do}aliasing. Use `saw` and the others instead of raw phases, or put it in a container with oversampling |
| a howl that grows | feedback above 1. Turn it down, and put a `drive` in the loop |
| *a module made infinite or invalid sound* | a filter that is pushed too far, or a division by zero. Find it by taking wires out |
| a low hum, or no level left | {^DC!what to do}DC. Put a `dc_blocker` after the thing that bends the wave |
| it is late | spectrum modules are. See *latency* in the inspector |

## The DAW doesn't find the plugin

{^DAW!doesn't find the plugin}

1. Is it in a folder that the DAW looks in? Usually `~/.clap` and `~/.vst3`. For VST3 it must be the whole folder that ends in `.vst3`.
2. Let the DAW scan again. Some remember that a plugin failed, and don't try again before you tell them to.
3. `ldd ~/.clap/smie.clap | grep "not found"` shows if something is missing.
4. Some DAWs that come as Flatpak or Snap can't see the files of the system, nor gcc. Then Smie can't work in them, but the exported plugins may.

## If Bitwig can't load a plugin

{^Bitwig!can't load a plugin}If the error says *No plugin found in file with sub path*, and names a plugin you have never made, Bitwig remembers something old. *Reindex this location* isn't enough. This is:

1. Close Bitwig.
2. Move `~/.BitwigStudio/index`, and the files `~/.BitwigStudio/cache/clap-metadata-*`, to some other place, so you can put them back.
3. Start Bitwig, and let it scan again.

## Mistakes in a graph

| message | what it means |
|---|---|
| *there is a loop, or something behind one* | {^loops!the message}something goes in a ring. Put a `delay1` or a `delay` in it. The menu offers to do it for you |
| *there is no module called ...* | the graph uses a module you don't have. Ask who made it. The file goes in your folder with modules |
| *made by a newer version* | get a new Smie |

## Mistakes in a module

{^errors, from gcc}The text is from gcc, and the line number is in your module. The first one is the one to read. The others often come because of it.

| gcc says | it is often |
|---|---|
| `expected ';' before ...` | a `;` that is missing on the line *above* |
| `'x' undeclared` | a name that is wrong, or that belongs to `state:`, and needs `s.` in front |
| `struct has no member named 'x'` | you wrote `s.x`, but it isn't in `state:` |
| `assignment of read-only ...` | something you can't change here. In `gfx:` the state can only be read, and a param can only be changed in `mouse:` |
| `undefined symbol` | a function that isn't there. A library that isn't named with `link`, or a unit without `uses` |
| `gcc isn't installed` | {^gcc!not installed}Smie can't make sound without it. `sudo apt install gcc`, or what your Linux calls it |

## A new module crashes everything

{^crashes}Three things are behind nearly all of them:

- An array that is read or written outside of its size. Is `pos` ever negative? Can the sample rate make something longer than there is room for?
- A loop that never ends, like `while (x > 1.0f) x -= 1.0f;` when `x` is infinite.
- A `state:` that is so large that there isn't memory for it, times all the voices.

To find out which, let gcc help you. Export the C code, and write a `main` around it like the one in [[For your own projects: the C code]]:

    gcc -g -fsanitize=address,undefined try.c my_graph.c -lm -o try && ./try

It stops at the exact line.

## Start fresh

{^reset}If the window looks wrong, *View, Reset layout* puts the panels back. If that doesn't help, close Smie, and move `~/.local/state/smie` away. It only has where things are in the window, and text you haven't saved.

To try without any of your own settings:

    XDG_CONFIG_HOME=/tmp/empty XDG_STATE_HOME=/tmp/empty build/smie

## Report it

{^bugs, how to report}What helps the most, in this order:

1. The graph, or the module. It is text, so it can be pasted.
2. What you did, what happened, and what you thought would happen.
3. What `bash info.sh` says.
4. If it crashed in a DAW: does it happen in `build/smie` too?

The place for it is [github.com/skei/Smie/issues](https://github.com/skei/Smie/issues).
