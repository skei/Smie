@part How it works
@intro What happens when you pull a wire. You don't need to know any of this to use Smie. But when something goes wrong, or when you want to change something that nobody thought anyone would want to change, this is the map.

# How Smie works

## The short version

{^how Smie works}Smie writes a program, and runs it. Each time you change the graph:

![](pipeline)

1. The graph is copied, and the containers are taken away, so there is only one flat graph left.
2. The modules are put in order, so that everybody has their input before they need it.
3. The code from all the modules is put together to *one* C file, `patch.c`.
4. {^gcc!how it is used}gcc makes a library of it, `patch.so`. This takes about a tenth of a second.
5. Smie loads the library, and gives it everything the old one remembered.
6. The sound goes over to the new one, in ten milliseconds.

There is no interpreter, no graph that is walked through for each sample, and no calls from one module to the next. In the end, your whole synthesizer is one loop, and gcc has seen all of it at once. It can move things around, keep values in registers, and take away what isn't used. That is why many small modules cost about the same as one large.

It is also why the exported plugin sounds just like it did in Smie. It is the same code.

## One library, and not one for each module

{^.so}{^compiling!live}A module is *not* compiled to a file of its own. All of the graph is compiled together, each time. This has some consequences that are good to know:

- There are never old, compiled modules on the disk that don't fit with the new ones.
- A mistake in one module stops the whole new version. The old one goes on playing, and you get the line that is wrong.
- A module that isn't in the graph is never compiled. So a mistake in it isn't found before you use it.
- It takes a little longer for large graphs: up to a second for the largest examples, on an ordinary machine.

This is what gcc is told, in `src/live/smie_program.h`:

```sh
gcc -std=c99 -O1 -w -fPIC -shared -Wl,-Bsymbolic -Wl,--exclude-libs,ALL -o patch.so patch.c -lm
```

`-O1` is chosen since it is quick to compile, and nearly as fast to run as `-O2`. Exported plugins get `-O2`, or what you write as `optimize` in `settings.cfg`. `-Bsymbolic` keeps the functions in one plugin from being mixed up with the ones in another.

The files are in a folder called `smie_XXXXXX` in `/tmp`, and are taken away again when the library has been loaded.

{^math.h, missing}If the machine has gcc, but not the files for programming in C (`math.h` and so on), Smie has small ones of its own that it uses instead. That is why gcc alone is enough for playing.

## What of Smie is made in the same way?

| part | how it is made |
|---|---|
| **The graph** | one `.so`, made while you work |
| **Extensions that you add** {^extensions!how they are compiled} | one `.so` each, made with gcc the first time and kept in `~/.cache/smie/extensions/` |
| **The built-in extensions, the window, the engine** | in Smie itself. They are made when *you* build Smie, and need g++ |
| **Configs, themes, templates, modules, units, containers** | text. They are read when they are needed |

So there is *one* large file with everything that is Smie, and it is used in three ways:

![](architecture)

- {^smie.clap}{^smie.vst3}`build/smie.clap` is a library with a CLAP plugin for each config.
- `build/smie.vst3/Contents/x86_64-linux/smie.so` is exactly the same file. The VST3 part is a thin layer around CLAP, in `src/vst3/`.
- `build/smie` is the same code once more, with a small program in front of it that pretends to be a DAW: it talks to JACK or PipeWire, and opens the window.

This is why Smie does the same things in all three places. And there is `build/smie-cli`, which only has the graph and the export in it, and needs neither a screen nor the toolkit.

## Going over to the new sound

{^crossfade}{^swapping running code}

![](swap)

The thread with the sound must never wait. So the window makes everything ready, and leaves a pointer. The thread with the sound picks it up when it begins on the next piece, and copies the memory of each module from the old program to the new one.

It finds out which belongs to which by the *name* of the module in the graph, and a number made from the code of its `state:`. If both are the same, it goes on where it was: filters, echoes, voices, all. If you have changed `state:`, that module begins again, and the others don't notice.

Then both are played for ten milliseconds, one softer and one louder, and the old one is sent back to the window, which takes it away. The thread with the sound never allocates or frees anything.

Turning a knob makes no new code. It is a number that is written in the program that is playing.

## 64 samples at a time

{^blocks, of 64 samples}The code never works on more than 64 samples at once, however large the blocks from the DAW are. `block:` runs once for each such piece, and notes are in between them, at the right sample. So things that move once for each block sound the same in all DAWs, at all settings.

## Loops

{^loops}{^feedback!how it works}If a graph goes in a ring, somebody has to be first. A module with an `early:` section can say what comes out before it knows what comes in, and all the delays do. So Smie begins there. If there is no such module in the ring, it can't be put in order, and you get the message about it, and a menu that offers to put one in.

## Voices

{^voices!how they work}The modules from `voices start` to `voices mix` are put in a loop of their own, that runs once for each note that sounds. What comes before is the same for all, and what comes after gets the sum. Smie finds out by itself which modules are where, by following the wires.

A voice that isn't used costs nothing. When all are in use, the one that is taken is one that has been let go, if there is any, or else the oldest.

## If something goes wild

{^broken numbers}{^safety}What comes out is limited to +12 dB while you are in Smie. If a module makes a number that isn't a number (it happens to everyone who writes filters), the whole graph is started again, and you get a message.

In exported plugins there is no limit. There, only broken numbers are stopped.

What Smie can't stop is a module that writes outside of its memory, or that never ends. It is C, and it is in the same process. In the DAW it can take the DAW with it. **So work on new modules in Smie on its own, and use the plugin when they are ready.** If something crashes, your text is in `~/.local/state/smie/unsaved/`, and is there again when you open the file.

## Threads

{^threads}

| thread | what it does |
|---|---|
| **sound** | plays. No locks, no memory, no files, no waiting |
| **window** | draws, listens to the mouse, changes the graph, runs gcc |
| **main** | in a plugin: what the DAW asks for, like saving and the list of knobs |
| **worker** | export, which takes some seconds |

One lock around the document is shared by all but the first. The first never touches it. What goes between is atomic numbers, and queues without locks.

## Exporting

{^export!how it works}The same C code is written to `export/<name>/`, with a small C++ file from `templates/clap/` that makes a plugin of it. `build.sh` there calls gcc for the C part and g++ for the window. The window uses the same front as Smie does, from `src/front/`, and what it needs of SA_Toolkit2. All of it ends in one file, with sounds and pictures.

You can change the template: it is `templates/clap/plugin.cpp` and `build.sh`, and what you write there is in all plugins you export after that. Words like `@NAME@` are replaced. Keep a copy, because a new version of Smie may bring a new template.

## What is on the disk

| where | what | can it be deleted? |
|---|---|---|
| `~/.config/smie/` | your configs, themes, settings, extensions, keyboards | it is yours. Back it up |
| `~/.local/state/smie/` | where the panels are, shortcuts you changed, text that isn't saved | yes. Smie looks like new again |
| `~/.cache/smie/` | extensions that are compiled | yes, always |
| `/tmp/smie_*` | while gcc works, or after a crash | yes, when Smie isn't running |
| `export/` in the Smie folder | source code for exported plugins | yes. It is made again |

# The graph file

{^graph file}{^.graph}A graph is text. You can read it, write it by hand, compare two versions, send it in a forum post, and make one with a script. It is also what is in the project of a DAW, and what is on the clipboard when you copy modules.

Here is a whole one:

!file examples/other/drone.graph

## The first line

{^graph file!versions}`smie-graph` and a number. The number says how new Smie must be to understand it. Smie always writes the lowest one that is enough, so a simple graph can be opened with an old version.

| from | because there is |
|---|---|
| 1 | nothing special |
| 2 | containers, or knobs that are shown on modules |
| 3 | a front |
| 4 | oversampling |
| 5 | a container that can be turned off |
| 6 | a theme |
| 7 | a spectrum through the wall of a container |
| 8 | sound files |
| 9 | `pass no` |
| 10 | whole numbers, or names for the values |
| 11 | a theme on one box |
| 12 | presets |
| 13 | another latency than the usual one |
| 14 | lists of values that are drawn |
| 15 | only the main knobs shown |
| 16 | pictures on the front |
| 17 | knobs that go from and to other places than the param |
| 18 | knobs that are lists |
| 19 | modules as small as icons |
| 20 | a picture through the wall of a container |

## All the lines

{^graph file!all the lines}A line that starts with `#` is a comment. Texts are in quotes if there are spaces in them. A line that Smie doesn't know is an error, since something would be lost if it was saved again.

| line | what it is |
|---|---|
| `plugin name "Warm Pad"` | and `id`, `vendor`, `url`, `version` and `description` in the same way |
| `plugin type effect` | or `generator` |
| `plugin voices 8` | 1 to 64 |
| `plugin mode poly` | or `mono`, `legato` |
| `plugin pass no` | a note effect that keeps other midi for itself |
| `plugin theme light` | the colors of the window |
| `node osc saw 100 40` | a module: its name, which one, and where it is in the graph. After that, the container it is in |
| `pin box in param cutoff = 1000 min 20 max 20000 unit Hz scale log` | a pin on a container |
| `switch box pass` | the container can be turned off, and then lets the sound through. Or `silent` |
| `oversample box 4` | 2, 4 or 8 |
| `latency spec 0.1` | another one than the module has to begin with |
| `values steps notes 0 3 7 12` | what is drawn in the module |
| `show osc` | shows knobs and picture on the module. Or only `knobs`, `main` or `picture`. `small` is an icon |
| `file player sound "sounds/voice.wav"` | a sound file |
| `set osc.freq 220` | a param or an input that isn't as it was made |
| `wire osc.out out.left` | |
| `knob filter.cutoff "Cutoff"` | on the plugin. `range 200 8000` and `show off/on` can come after |
| `preset "Soft" filter.cutoff 400 env.attack 0.5` | |
| `front size 600 300` | and `front box`, `text`, `view`, `picture`, `knob`, `knob_picture` and `presets`, each with where it is and how large |

!include docs/modules.md | Graph file | 1

## Making graphs with a script

{^scripts, that make graphs}Since it is text, any language can write one. This makes a hundred oscillators, a little out of tune, which nobody would do by hand:

```python
print('smie-graph 1\nplugin name "Hundred"\nplugin id "org.example.hundred"')
print("node out audio_out 0 6000")
print("node quiet gain 0 5900\nset quiet.gain 0.01")
last = None
for i in range(100):
    print(f"node o{i} saw {i * 90} 0\nset o{i}.freq {55 * (1 + (i % 8)) * (1 + i * 0.0003)}")
    if last is None: last = f"o{i}.out"
    else:
        print(f"node a{i} add {i * 90} {i * 50}\nwire {last} a{i}.a\nwire o{i}.out a{i}.b")
        last = f"a{i}.out"
print(f"wire {last} quiet.in\nwire quiet.out out.left\nwire quiet.out out.right")
```

    python3 hundred.py > hundred.graph
    build/smie-cli check hundred.graph
    build/smie hundred.graph
