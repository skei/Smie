# Architecture

Status: a mix. Built: actions, layout, configs, several plugins from one file, threads and swapping. Loadable extensions are built too. Still a proposal:
document types, compilers and exporters as extensions of their own kind, and focus chains.

Where it is in the code:

| part | file |
|---|---|
| config, actions, layout, text editing | `src/core/`, no GUI |
| what a panel and an extension can do | `src/app/smie_panel.h`, `src/app/smie_app.h` |
| the list of extensions | `src/extensions/smie_extensions.h` |
| what a loaded extension can do | `src/api/smie_api.h` |
| the window: menus, toolbar, tabs, dividers | `src/app/smie_shell_widget.h` |
| the box that asks for a text, see `SMIE_App::askText` | `src/app/smie_dialog.h` |
| text with line numbers and colors, used by the editor and the C code | `src/app/smie_text_panel.h` |
| the clipboard, shared with other programs | `src/app/smie_x_clipboard.h` |
| the front: drawing and mouse, shared by the panel and the exported plugins | `src/front/`. The panel is `src/extensions/smie_ext_front.h` |
| finding configs, and the plugins | `src/app/smie_configs.h`, `src/app/smie_plugin.cpp` |

    +--------------------------------------------------------------+
    | front ends:   standalone exe    |    CLAP / VST3 plugin       |
    +--------------------------------------------------------------+
    | extensions:   graph | text editor | browser | inspector |     |
    |               compilers (gcc) | exporters | audio ...         |
    +--------------------------------------------------------------+
    | core:         registry | actions | documents + selection |    |
    |               panel layout | config                           |
    +--------------------------------------------------------------+
    | SA_Toolkit2:  window, painter, widgets, plugin formats, base  |
    +--------------------------------------------------------------+

## Core

| part | job |
|---|---|
| registry | extensions register things in it, others look them up by id |
| actions | named commands: id, title, `enabled(context)`, `run(context)` |
| documents | open files, undo history, current selection, "changed" notifications |
| panel layout | tree of splits and tabs, saved with the config |
| config | which extensions, which layout, shortcuts, settings |

The core does not know what a graph, a sound or a compiler is.

The document and code generation parts must build without any GUI, so they can be tested from the
command line. The prototype already splits it this way (`core.cpp` / `editor.cpp`), and we keep it.

## Extensions

An extension is one function that registers contributions:

| contribution | example |
|---|---|
| panel | graph view, inspector, console |
| action | `graph.add_module`, `file.export` |
| menu entry | a place in a menu + an action id. No code of its own |
| document type | `.graph`, `.mod`, `.txt` |
| compiler | in: source text. out: callable symbols, or errors with file and line |
| exporter | in: document + options. out: files |
| module library | a folder of `.mod` files |

That is the whole wish list. Today extensions can add panels and actions. Exporters are actions, and the rest is for later.

There are two kinds:

1. **Built in.** A function in `src/extensions/`, compiled into Smie, that gets the whole `SMIE_App`.
2. **Loaded.** A directory with C or C++ files in `extensions/` or `~/.config/smie/extensions/`. It only sees `src/api/smie_api.h`, which is plain C.
   `SMIE_Loader` (`src/app/smie_loader.h`) compiles and loads it, and `src/extensions/smie_ext_loaded.h` is the other side of the interface.

The config uses the name of both kinds in the same way. If a built-in one has the same name, that is the one you get.

Widget classes can't safely cross this border: SA_Toolkit2 is header-only, so each binary has its own copy of every class, and a different version or
compile flag changes the layout. So panels in loaded extensions draw with the same nine functions as `gfx:` in modules, and get mouse and keys as small structs.

- What is compiled is kept in `~/.cache/smie/extensions/`. The name has a number made from all the files, so it is only compiled again after a change,
  and a file is never written over while another Smie uses it.
- A file called `flags` in the directory has more words for gcc, like `-lcurl`. Without any source files, `<name>.so` in the directory is used.
- All calls come with the document locked, from the window or the main thread. An extension with its own thread must not call the host from it.
- `smie_host` only grows at the end. `smie_panel` and the other structs an extension fills in never change; something new gets a new struct.
- Built-in extensions still use more than this. Moving some of them over to the C interface is the way to find out what it lacks.

Loaded extensions are native code with full access. Only load what you trust.

## Panels

The layout is a tree. Inner nodes are *split* (horizontal/vertical, with draggable divider) or *tabs*.
Leaves are panels. This covers side panels, bottom panel, main view, stacking and tabs with two node
types, and "docked where?" is simply the place in the tree.

    split h
      inspector                    220 px
      split v
        tabs: graph | code         rest
        tabs: detail | console     180 px
      browser                      240 px

- Sizes are either pixels or "rest". Side panels keep their size when the window grows.
- Panel properties: id, title, minimum size, single or many instances.
- The icon bar and the tab row are the same thing with different settings: a list of panels, one visible.
- Detached panels are a third kind of root: another window with its own layout tree. In the plugin
  version, keep them as pop-ups inside the editor window, because hosts differ in how they treat
  extra windows.

A panel that is closed remembers the panels it shared tabs with, or the part it was beside, and their sizes (`SMIE_Place` in `smie_layout.h`).
So it finds its way back also when other things have moved.

A panel that sets `MContentHeight` gets a scroll bar. `hint(rect,text)` while drawing shows a text at the bottom of the window when the mouse is there.

Panels don't talk to each other. They follow the shared **selection**: click a module in the graph, and
the inspector and the detail view update because the selection changed.

## Actions, focus and selection

Context passed to every action:

    document     active document
    selection    list of (type, id), may be empty or mixed
    focus        chain from the focused widget up to the window

A shortcut looks for a handler along the focus chain, innermost first. So Ctrl+C in a text field copies
text, and in the graph copies modules, without either knowing about the other. This answers the
"hierarchical focus" question: it is the panel tree, walked upwards.

Built in M4, in a simpler form: the panel that was clicked last has the keyboard, and gets each key first. If it doesn't use the key, it can be
a shortcut. The panel can also take over an action (`getAction` in `smie_panel.h`), so Copy and Undo mean the text when you are in the editor,
in the menus and the toolbar too.

An action declares which selection types it accepts, and "one" or "many". Menus use this to grey out.
Every action that changes a document creates one undo step. There is no script language
(decision 70). Extensions in C can add and run actions.

## Config files

They are in `configs/` in the Smie folder, and in `~/.config/smie/`. If a file with the same name is in both, the last one is used.

`settings.cfg` is different: it is for all the apps, and both files are read. Below `[sound]` is what Smie as a program of its own is connected to, see `src/core/smie_own_host.h` and `src/standalone/smie_jack.h`. `[folders]` has `modules`, `containers`, `graphs`, `export`, `clap` and `vst3`. A config can have
a `[folders]` too, and that one counts most. A path that begins with neither `/` nor `~` is inside the Smie folder. The code is in `src/app/smie_folders.h`.

`keyboards.cfg` is what the knobs on MIDI keyboards send, for Smie as a program of its own. Both files are read here too, and for a keyboard that is in both, the
one in `~/.config/smie/` is used. *Learn* writes there. The numbers are read in `src/core/smie_keyboards.h`. `src/core/smie_hardware_knobs.h` turns the knobs, in the thread
with the sound, and `src/app/smie_app_knobs.h` has the menu. Each keyboard has a port of its own in JACK, `midi_in`, `midi_in2` and so on, so two with the same numbers don't disturb each other.
`daw_on` and `daw_off` are for keyboards with a port of their own for DAWs. `src/standalone/smie_daw_mode.h` sends them from the port `control`, and looks in `/proc/asound` to see if another program has that port.
`screen` is for a keyboard with a screen like the one on Launchkey MK4. `src/core/smie_knob_screen.h` makes the messages, and only what has changed is sent. `lights` is for the lights in the buttons, in the same file.

MPE is midi where each finger has its own channel. `note_zones` in `src/graph/smie_notes.h` knows which channels those are, and how far the bend goes on each (RPN 6 and 0), so exported plugins can do it too. When a key is let go, its bend, pressure and slide are moved into the note, because the channel is free for the next finger. Keyboards only tell about MPE once, so `SMIE_Engine` tells it again to each new program, and `src/standalone/smie_mpe.h` finds it out from what is played, if the keyboard told it before Smie was started. In CLAP and VST3 the DAW sends note expressions instead.
From the DAW port only the drum pads (channel 10) go to the graph.

```ini
[app]
name       = Synth Builder
id         = org.example.synth-builder    # the DAW uses this to find the plugin again
plugin     = yes                          # show it in the DAW
extensions = files edit graph knobs code text log shortcuts
menu       = yes                          # or only some of the menus: Patch Sound View
graphs     = all                          # matching: list only the graphs that are the same as type
tabs       = yes                          # no: the panels have no tabs, and stay where they are
toolbar    = file.save | edit.undo edit.redo
status     = yes                          # no: without the line at the bottom
scale      = 1                            # the size of everything, 0.5 to 3
width      = 1100
height     = 720
start      = examples/effects/echo                # the graph in a new window
type       = effect                       # or instrument: takes notes and has no sound in, and New gives a synth.
                                          # or notes: a note effect, with no sound at all
sound      = yes                          # no: only for editing text

[layout]
root       = split-h files:150 middle:* knobs:240
middle     = split-v main:* log:80
main       = tabs graph* editor code

[keys]
F5         = file.export_clap
F6         = file.export_vst3
```

| extension | panels | actions |
|---|---|---|
| `files` | `files` | `file.new`, `file.open`, `file.open_from`, `file.save`, `file.save_as` |
| `export` | | `file.export_clap`, `file.export_vst3` |
| `edit` | | `edit.undo`, `edit.redo` |
| `graph` | `graph`, `modules`, `inspector` | `edit.cut`, `edit.copy`, `edit.paste`, `edit.duplicate`, `edit.delete`, `edit.select_all`, `view.show_all`, `module.find`, `module.show`, and `container.` pack, unpack, open, leave, save |
| `knobs` | `knobs` | |
| `front` | `front`, the front of the plugin | |
| `code` | `code` | |
| `text` | `editor` | `text.new`, `text.open`, `text.save_as`, `text.close`, `text.find`, `text.find_next`, `text.find_previous`. Without `files` and `edit`, also `file.new`, `file.open`, `file.save`, and `edit.` undo, redo, cut, copy, paste, select_all |
| `keys` | `keys`, a piano | |
| `log` | `log` | |
| `shortcuts` | `shortcuts` | |

With both `graph` and `text`, there is also `module.new`, `module.edit` and `module.copy`.

The panels `modules` and `files` are both made from `SMIE_BrowserPanel` (`src/extensions/smie_ext_browser.h`): search, groups, a short text, and dragging to
another panel. A new one only has to say what is in the list.
Under the list of modules is the module itself. `src/app/smie_preview.h` compiles it and plays it for a moment, in a thread, and the graph panel draws it. Under the list of files is the front of a graph, drawn by `src/app/smie_front_preview.h`.
A click on a module there opens the manual: `docs/smie-manual.pages` says which page, and `tools/open_manual.sh` knows how the programs for pdf files are told about it.

There is also `view.larger`, `view.smaller`, `view.reset`, and `view.<panel>` for each panel.

- `split-h` is side by side, `split-v` is on top of each other, `tabs` shows one at a time. Each name is a panel, or another line in `[layout]`.
- A size is a number, or `*` for the rest. `*2` gets twice as much of the rest as `*`. A `*` after a name in `tabs` is the one that is shown first.
- User changes (moved tabs and dividers, the scale) are saved in a separate file in `~/.local/state/smie/`.
  The cfg stays a clean design that can be shared. When the layout in the cfg is edited, the saved changes are dropped.
- The same file has `[places]`, where closed panels were, and `[keys]`, the shortcuts that are changed in the panel *Shortcuts*.
- Later: an action, *Install as application*, writes a `.desktop` file that starts Smie with that config.
  That is the desktop icon and menu entry from the brainstorm.

### Several plugins from one binary

A plugin can't be given a command line. But one `.clap` or `.vst3` file may contain many plugins, and
SA_Toolkit2's registry supports that: at load, scan the config folder and register one descriptor per
config marked as a plugin. "Synth Builder" and "Effect Builder" then appear as separate plugins in the DAW.

- The plugin id comes from `id` in the config, never from the file name.
- A new config shows up after the host rescans. Some hosts cache scans, so test this in the ones we use.
- The configuration's id and the whole document are saved in the plugin state, so a DAW project still
  opens when the config has been edited.

## Threads

| thread | may do |
|---|---|
| audio | run the compiled graph. No locks, no allocation, no file access |
| gui | input, painting, actions |
| main (plugin host) | state save/load, activate, parameters info |
| worker | compile, export |

In SA_Toolkit2 the embedded X11 editor has its own event thread, which is not the host's main thread. The
host can therefore ask for the state while the user is dragging a module. Rules:

- A panel in its own window has its own gui thread, since each SAT_Window has one. They all take the lock before they do anything.
- Windows are made and removed by the main window, while the document is *not* locked, because removing one waits for its thread.
- One lock around the document, used by gui, main and worker. The audio thread never touches it.
- The worker copies the document under the lock, and generates code from the copy.
- Work that CLAP reserves for the main thread is requested with `request_callback`, never called from gui.

### Swapping running code

1. worker compiles a new program, and allocates and initializes its state
2. worker hands the pointer to the audio thread
3. audio thread switches at a block boundary, with a short crossfade
4. the old program goes back through a queue, and the worker frees it

Built this way in `src/live/smie_engine.h`, except that the gui thread does the compiling, since it takes only about 0.1 s.

Notes that are playing go on when the graph is changed. All voices, and the states in them, are copied like the other states.
The generated code never works on more than 64 samples at a time. Then things that move once per block, like glide, sound the same in all hosts.
Notes from the host come in the audio thread, between two pieces of sound. Notes from the piano in the window wait in a queue without locks.

Containers only exist in the editor. `SMIE_Graph::flatten` takes them away before the code is made, so the code generator, voices and
loops don't know about them. The tests check that the code is exactly the same with and without. `src/graph/smie_container.h` puts nodes in containers and takes them out.
A container with many of the same is made into that many containers first, in `makeCopies`, with `_copy2` and so on after the names. The ones that are copies know which node they are a copy of (`copy_of`), and the code generator lets them use its knobs, lists and files. `src/graph/smie_copies.h` makes such a container in the editor.

In a container with any order (`order <container> <names>` in the file), each effect is connected to the same pins. `flatten` leaves two nodes: one before the effects and one after. What is between them is written in a loop with a `switch`, one turn for each place, so there is no delay from one effect to the next. The order is one param, a number for each possible order (`SMIE_GetOrder` in `src/front/smie_front_item.h`). A new effect at the end of the list doesn't change the numbers that are there. `src/graph/smie_order.h` makes such a container in the editor.
`src/graph/smie_drop.h` decides what happens when a module is dropped on a wire, a pin or another module.
`src/graph/smie_closer.h` moves what is below when modules become small, and back again, and `src/graph/smie_icons.h` has the icons.

`gfx:` sections run in the gui thread, and read the state while the audio thread writes it. They get it as `const`. A picture can show half of a change,
and the next one, 1/30 of a second later, is right again.

Changing a knob must not recompile. Values live in the program's parameter memory.

## Safety

- User code runs in the same process. A bad pointer or endless loop takes down the host. Recommend
  developing in the standalone version. A separate process for the compiled code is a possible later step.
- A graph contains source code, so opening one from someone else runs their code. Before compiling a
  document that was not made on this machine, ask. This also covers DAW projects.
