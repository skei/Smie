# Extensions

{^extensions}A module changes the *sound*. An extension changes *Smie*: what is in the menus, and which panels there are. It is a folder with a C file in it. Smie finds it, builds it when it starts, and there it is.

![Smie with two extensions, Hello and XY pad, in panels of their own](windows/extensions.png)

## What are they good for?

Things that belong to the way *you* work:

- **Two knobs with one hand.** `xy` comes with Smie: a pad for any two knobs.
- **Making many things at once.** Put in sixteen of a module, with wires. Turn all knobs a little by chance. Give every module a better name.
- **Checking.** Which wires go nowhere? Which modules are never heard? How many voices do I need?
- **Sending it further.** Export the C code, build it for your board and send it over, with one key.
- **Playing in other ways.** A panel with chords, a grid like on a Launchpad, a sequencer that writes notes into Smie from outside the graph.
- **Help.** A panel with the module reference, or your own notes about the sound you are making.
- **Other compilers.** `c_code` is 42 lines, and is all that is needed for *Export C code*. Another one can turn the same code into something for Faust, a microcontroller, or a game engine.

Since a config chooses which extensions there are, an extension can also be a whole program: see [[Configs]].

## What can they do?

{^extensions!what they can do}

| | |
|---|---|
| **Actions** | new lines in the menus, in menus that are there or new ones, with a shortcut. They can be on the toolbar of a config |
| **Panels** | with a drawing of their own, the mouse and the keyboard. They can be moved, closed and put in own windows like the others |
| **The graph** | read all of it as text, change it, and give it back. It is one step in *Undo*, and what isn't right is refused, with a message |
| **What is selected** | read it and change it |
| **Knobs** | how many there are, their names and values. Turn them, so the DAW can record it |
| **Notes** | play them |
| **The C code** | get it, and the header |
| **Other actions** | run any of them: save, export, open a panel |
| **Messages** | in the line at the bottom, or as an error |

And it is C, in the same process, so it can do anything a program can: read files, talk on the network, start other programs. That is also why you should only use extensions from people you trust.

## And what can't they do?

{^extensions!what they can't do}

- **Change panels that are there.** They can't draw on top of the graph, or put a button in the inspector.
- **Add kinds of documents, or compilers.** That is a plan, and not something that is there.
- **Be in the exported plugins.** An extension is a part of the workshop, not of what you make there.
- **Handle sound.** The sound belongs to modules. An extension can turn a knob, but it isn't told about samples.
- **Use threads of their own to call Smie.** All calls must come from inside `draw`, `mouse`, `key` or an action. A thread of your own can do the slow work, and leave the answer where `draw` finds it.

If you need one of these things, you can change Smie itself: see [[Hacking Smie]].

## The ones that come with Smie

{^extensions!built in}Smie itself is a small window with nothing in it. *Everything* you see is extensions. Most are built in, since they need more than the simple interface gives:

| name | what it gives |
|---|---|
| `files` | New, Open and Save, and the panel *Files* |
| `export` | Export CLAP and Export VST3 |
| `edit` | Undo and Redo |
| `graph` | the graph, the modules and the inspector, and most of what is in *Edit* and *Container* |
| `knobs` | the panel *Knobs*, with the presets |
| `front` | the panel *Front*, where you make the window of your plugin |
| `code` | the panel *C code* |
| `text` | the editor |
| `keys` | the piano |
| `log` | *Messages* |
| `player` | the list and the front of Smie Player |
| `shortcuts` | the panel where you change the shortcuts |

And three are in the folder `extensions/`, as C files:

| name | what it gives |
|---|---|
| `hello` {^hello, extension} | a panel that counts how many times you click, and an action. It is meant to be copied |
| `xy` {^xy, extension} | a pad that turns two knobs. Click the names to choose which |
| `c_code` {^c_code, extension} | *Export C code* in *File* |

Try them: add their names at the end of `extensions` in a config, and start it again. Then find the panel in *View*.

    extensions = files export edit graph knobs front code text keys log shortcuts xy hello

## Can I replace one that is built in?

{^extensions!replacing}Yes and no. If yours has the *same name* as a built-in one, the built-in one is used. But a config doesn't need to have the built-in one. So leave `log` out of the line, write `my_log` instead, and put `my_log` in the layout. What you make can only use the interface below, though, and that isn't enough to make a new `graph`.

For the loaded ones it is simple: `~/.config/smie/extensions/xy/` is used before `extensions/xy/`.

## Make your own

{^extensions!making one}

1. Copy `extensions/hello` to `~/.config/smie/extensions/mine`, and change the name of the C file if you like. All `.c` and `.cpp` files in the folder are used.
2. Change `"hello"` and `"hello.say"` in it to something with your own name.
3. Add `mine` to `extensions` in a config. Your own configs are in `~/.config/smie/`, see [[Configs]].
4. Start Smie. If there is a mistake, it is in *Messages*, with file and line. Fix it, and start again.

It is built once, and again when a file in the folder has changed. What was built is in `~/.cache/smie/extensions/`. More words for gcc, like `-lcurl`, go in a file called `flags`. If you want to give an extension away without the source, let there only be a `mine.so` in the folder.

This is all of `hello`:

!file extensions/hello/hello.c

## How it hangs together

`SMIE_EXTENSION("Hello",start,stop)` is what Smie looks for. `start` gets a pointer to `smie_host`, which is a list of functions: everything you can ask Smie for. You add panels and actions there, and give back a pointer to your own things, which you get again in all the calls.

Everything that is drawn goes through `smie_canvas`, which is the same small set of functions as `gfx:` in modules have. `theme` chooses a color from the theme, so your panel fits in, also when someone uses the light one.

A panel is drawn again when something happens in it, or in the graph. If it should move all the time, there is a function for it: return 1 from `moving`.

## A longer one: chances

{^extensions!example}This one turns all the knobs a little. Press the keys some times, and keep what you like as a preset. It is a whole extension:

```c
#include <stdlib.h>
#include "smie_api.h"

typedef struct chances { const smie_host* host; } chances;

static void turn_all(void* self) {
  const smie_host* host = ((chances*)self)->host;
  int count = host->get_num_knobs(host);
  for (int i=0; i<count; i++) {
    smie_knob knob;
    if (!host->get_knob(host,i,&knob)) continue;
    float position = knob.position + 0.2f * ((float)rand() / (float)RAND_MAX - 0.5f);
    if (position < 0.0f) position = 0.0f;
    if (position > 1.0f) position = 1.0f;
    host->set_knob(host,i,position);
  }
  host->end_edit(host);
  host->say(host,"turned all the knobs a little");
}

static void* start(const smie_host* host) {
  chances* me = (chances*)calloc(1,sizeof(chances));
  smie_action action = { "chances.turn", "Turn all knobs a little", "Edit", "Ctrl+Shift+R", me, turn_all, NULL, NULL };
  if (!me) return NULL;
  me->host = host;
  host->add_action(host,&action);
  return me;
}

static void stop(void* self) { free(self); }

SMIE_EXTENSION("Chances",start,stop)
```

## All of the interface

{^smie_api.h}{^extensions!reference}This file is all an extension can know about Smie. It only grows at the end, so an extension you make today works with the next version too.

!api
