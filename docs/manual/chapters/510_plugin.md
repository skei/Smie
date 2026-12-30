@part Making plugins
@intro From a graph that works to something others can use, give away or sell. You can do all of it without writing code. If you do write code, there is more to win.

# From graph to plugin

## Exporting

{^export}{^CLAP}{^VST3}**Export CLAP** (Ctrl+E, or F5) and **Export VST3** (Ctrl+Shift+E, or F6) do the same work, and put the result in `~/.clap` or `~/.vst3`, or where [[Settings]] say. It takes some seconds. You can go on playing while it works, and the line at the bottom says when it is done.

![](pipeline)

A folder with the source code is left in `export/<name>/`. Everything in it is written again each time, so copy it first if you want to change something by hand.

From the command line, `build/smie-cli export my.graph` does both.

## Before you export

{^export!checklist}Click the background of the graph, and go through the inspector.

| | |
|---|---|
| **Name** | what the DAW shows |
| **Id** | {^id!of a plugin}how the DAW finds it again. It is made from the vendor and the name, like `org.yourname.warmpad`. It must be different from all other plugins in the world, and **it can never change** after somebody has used it in a song |
| **Vendor, url** | you. They are filled in from `[export]` in `settings.cfg` |
| **Version** | {^version!of a plugin}`1.0.0` to begin with. Make it higher each time you give out a new one |
| **Description** | one line. Some DAWs show it |
| **Type** | an effect, or something that makes sound. With `notes` and without `audio_in` it is always an instrument, and with notes and no sound at all it is a note effect. Smie finds that out |
| **Voices** and **Plays** | for instruments, see [[Notes and voices]] |
| **Knobs** | names that are short, and in a good order. The order can't change later, only grow at the end |

And then look at the front, make a few presets, and turn every knob from one end to the other while it plays. If a place on a knob sounds bad, let *From and to* stop it before that.

## What an exported plugin has

{^exported plugins}

- **Everything in the graph**, as machine code. The user can't see the graph.
- **The window** you have made in *Front*. It can be made larger and smaller by dragging the corner, if the DAW allows it.
- **Knobs** with names, units, ranges, whole numbers and names for the values. They can be automated, and with CLAP they can be modulated, also for each note.
- **Presets**, in the window and in the DAW's own list.
- **Sounds and pictures** that the graph uses, inside the file. There is room for four minutes of sound in mono for each file, or two in stereo.
- **Right button on a knob**, to type a value. On a picture of a sound, to choose another file.
- **Notes, MPE, sidechain, more outputs**: what the graph uses, and only that.
- **The tempo of the song**, latency and tail, remote control pages and names on the keys.
- **CLAP and VST3** in the same library: `name.clap`, and the file in `name.vst3/`, are the same.

## What it can't do

{^exported plugins!what they can't do}

- It can't save presets of its own. The DAW does that.
- The list of knobs can't change while it runs.
- It has one window. No pages or tabs, except those you draw yourself in a module.
- It doesn't run on Windows or Mac.
- It can't be opened in Smie again. **Keep the graph.** The plugin is the bread, and not the recipe.

If you need any of this, the source code in `export/<name>/` is yours, and is ordinary C and C++.

## The file you get

A small effect is a few hundred kilobytes, and most of that is the window. It needs glibc, X11, xcb and OpenGL, which every Linux desktop has.

`GUI=0 ./build.sh` in the export folder makes the plugin without a window, and without needing any of the graphics libraries. Then the DAW shows its own knobs.

# Giving plugins away

{^giving plugins away}{^distribution}

![](distribution)

## Build it for others

A plugin that works on your machine may not start on another. There are two reasons, and one thing to do for each.

**The libraries.** Write `RELEASE=1` when you build it for others:

    cd export/warm_pad
    RELEASE=1 ./build.sh

{^RELEASE=1}Then the xcb libraries that not everybody has, and the C++ library, are inside of the plugin. `ldd warm_pad.clap` shows what it still needs. It should only be things like `libX11`, `libxcb`, `libGL`, `libm` and `libc`.

**The age.** {^glibc!and exported plugins}A plugin only starts on a Linux that has a glibc as new as the one it was built with. If you build on the newest Fedora, people with an older Ubuntu can't use it. Build on the oldest system you want it to work on. A virtual machine or a container with Ubuntu 20.04 is fine for this, and so is an old compiler from conda-forge. How, is in [[Building Smie]].

    objdump -T warm_pad.clap | grep -o 'GLIBC_[0-9.]*' | sort -V | tail -1

shows what yours needs.

**And the processor.** Don't use `-march=native` in what you give away.

## What to put in the package

| file | why |
|---|---|
| `warm_pad.clap` | the plugin. People put it in `~/.clap` |
| `warm_pad.vst3/` | the same for those who use VST3. It is a folder, and all of it goes in `~/.vst3` |
| `licenses.txt` | {^licenses!of plugins}the licenses for what is inside. Smie writes it in the export folder. It must follow the plugin |
| `README.txt` | see below |
| your own license | if you don't write one, people don't have permission to do anything |

`tar czf warm_pad-1.0.0-linux.tar.gz warm_pad/` makes one file of it.

## What to write in the README

{^README, for a plugin}Good documents make people use a plugin more than once. It doesn't need to be long.

- **What it is**, in one sentence. Not "a revolutionary synthesis experience", but "a pad with seven saws and a warm filter".
- **What it needs**: 64-bit Linux, X11 or XWayland, OpenGL 3.2, glibc (the number from above), and a DAW with CLAP or VST3.
- **How to install it**: the two folders.
- **What the knobs do**, if it isn't obvious. Especially the ones you are proud of.
- **What is special**: that it has a sidechain, wants notes from another track, has more outputs, or is late (*latency*).
- **How to say that something is wrong**, and what to write then: the DAW, the Linux, and what they did.
- **Your version, and what is new.**
- If you like: *made with Smie*. You don't have to.

## May I sell it?

{^selling plugins}{^licenses}Yes. What you make is yours: open or closed, free or not. Smie and SA_Toolkit2 are MIT, and nothing in an exported plugin is GPL. The only rule is that `licenses.txt` follows it.

Two things to look at first:

- If you have used **modules from others**, they decide about those.
- If a module uses a **library** (`link` or `package`), look at its license. A GPL library in the plugin means that the plugin must be GPL too.

And sounds and pictures have owners, like everything else.

## New versions

{^versions, new}

- Keep the **id**, always. If you change your mind about the *name*, that is fine.
- Only add **knobs** at the end of the list. Old songs know them by number.
- If a new version **sounds different**, it is kinder to give it a new id, and let people have both. Someone has a finished record with the old one.
- Keep the graph, and your own modules, for each version you give out. Git is good for that, since everything is text.

## Test it first

{^testing!plugins}

1. Put it in a DAW you don't use. REAPER is free to try, and strict in other ways than Bitwig.
2. Save a project, close the DAW, open it again. Does it sound the same?
3. Change the sample rate to 44100 and 96000. Change the size of the blocks to 32 and 2048.
4. Automate a knob, quickly. Are there clicks? `smooth` on the param helps, see [[Writing modules]].
5. Put in ten of them.
6. [clap-validator](https://github.com/free-audio/clap-validator) checks many of the things that DAWs trip over.
7. Give it to one friend with another kind of computer, before you give it to everybody.

# For your own projects: the C code

{^C code, export}`build/smie-cli export my.graph --target c`, or *Export C code* from the extension `c_code`, gives you one `.c` and one `.h` file. No DAW, no window, and nothing else is needed than a C compiler. It has been used in tests on the command line, and it can go into a game, a JUCE plugin, a phone, or a small board with a sound chip.

It never allocates memory, never waits, and never opens a file. The names in it come from the graph, so it can be read.

Here is a whole program that plays a graph called *Smie Echo* on some sound:

```c
#include <stdlib.h>
#include "smie_echo.h"

int main(void) {
  static float left[512], right[512];                    /* your sound */
  const float* in[2]  = { left, right };
  float*       out[2] = { left, right };                 /* it may be the same place */

  smie_echo* echo = (smie_echo*)malloc(smie_echo_size());
  smie_echo_init(echo,48000.0f);
  smie_echo_set_value(echo,0,0.4f);                      /* the first knob */

  for (int i=0; i<100; i++) {
    /* ... put 512 new samples in left and right ... */
    smie_echo_process(echo,in,out,512);
    /* ... and send them on ... */
  }
  free(echo);
  return 0;
}
```

!include docs/modules.md | Generated code | 1

## Which modules work there?

All that don't need a library on the machine. The pictures are optional: if you don't call the functions that draw, nothing is drawn. Things like `fft` and `reverb` need some memory: `smie_echo_size()` tells how much for the whole graph.
