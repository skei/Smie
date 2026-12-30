# Hacking Smie

{^hacking Smie}{^source code}Smie is MIT, and there is no magic in it: about thirty thousand lines of C++ in files with a comment at the top of each, no build system but a short script, and `bash build/compile` takes about a minute. Take it apart. Everything in this chapter is allowed, also to give away what you made of it.

## Four ways in, from the easiest

| you want to | change | and then |
|---|---|---|
| move, hide or rename things, or make an app with other panels | a config, see [[Configs]] | start it again |
| change the colors | a theme | start it again |
| change what a sound does | a module or a unit | save it, and it is heard |
| add a panel or an action | an extension, see [[Extensions]] | start it again |
| change what an exported plugin is | `templates/clap/` | export again |
| change the front, the graph, the code that is made, anything | `src/` | `bash build/compile` |

## Where is what?

{^source code!map}The first folder is the one at the bottom, and none of them knows about the ones further down in this list.

!source_map src/graph

The heart. A graph, and how it becomes C. No window and no sound here, so it can be tested alone, and used in other programs. `smie_codegen.h` is the file to read if you only read one.

!source_map src/core

Small, general things: configs, actions, texts, sound files.

!source_map src/live

Runs gcc, loads what it makes, and plays it.

!source_map src/export

!source_map src/front

The front of a plugin. The same code is in Smie and in the exported plugins, so what you change here changes both.

!source_map src/app

The window, and the one document. `smie_app.h` ties it together.

!source_map src/extensions

What you see: each panel, and its actions. A good place to begin. `smie_ext_code.h` is the shortest one with a panel.

!source_map src/standalone

Only for Smie as a program of its own.

!source_map src/vst3

Makes a CLAP plugin into a VST3 plugin too. It doesn't know anything about Smie, so it can be used for any CLAP plugin.

!source_map src/cli

## Some first things to try

{^source code!first things to try}

- **The size of the grid, the thickness of the wires**: look for `drawWire` in `smie_ext_graph.h`.
- **How long the crossfade is**: `smie_engine.h`.
- **A new word in the header of modules**: `smie_module.h` reads it, and `smie_codegen.h` uses it.
- **A new name for the code**, like `song_beat`: put it in `smie_codegen.h`, and in the list in `SMIE_IsName` in `smie_text.h`, so nobody calls a pin that.
- **A new thing in the graph file**: `smie_graph.h`. Raise the number in the first line only for graphs that use it.
- **A new kind of file to export to**: `smie-cli` and `c_code` show how little is needed.

## The style

{^source code!style}Simple and old-fashioned, on purpose. Headers only. Few classes, and few templates. No exceptions in the plugin. `std::string` and `std::vector` where they help, and never in the thread with the sound. A comment at the top says what the file is for, and the comments below say *why*. No libraries, except what a Linux desktop already has.

`SMIE_` is in front of the types, `M` in front of members, and `A` in front of arguments. It is the same as in SA_Toolkit2.

## Tests

{^testing!Smie itself}

    bash test/run.sh                  # all of it, takes some minutes
    bash test/run.sh code modules     # only two of the parts

The parts are `code`, `modules`, `live`, `export`, `plugin`, `window`, `files`, `panels`, `front`, `play`, `extension` and `programs`. It plays modules and measures them, exports plugins and loads them again, and opens the window on a screen that isn't there and clicks around in it. What isn't installed is skipped, with a line that says so.

If you change something in `src/graph`, the part `code` tells you within seconds if the code that comes out has changed.

## Smie as a part of something else

`src/graph/` and `src/core/` need nothing but a C++17 compiler. With those, any program can open a graph and get C code:

```cpp
#include "graph/smie_codegen.h"
```

`src/cli/smie_cli.cpp` is a hundred and fifty lines, and does just that. It is a good example.

## Giving something back

If you make a module, an extension or a unit that others may want, show it to people. If you find a mistake in Smie, tell about it, with a graph that shows it. And if you make something completely different out of it, tell about that too. That is the best part.
