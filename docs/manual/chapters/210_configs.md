@part Setting it up
@intro Smie works without any of this. But nearly everything about it can be decided in small text files: what the program is called, which panels it has, where files are saved, what the colors are, and which knob on your keyboard does what.

# Configs

## What a config is

{^config}Smie, Smie Synth, Smie Notes and the two players are the same program. What makes them different is a *config*: a small text file which says what the program is called, which parts it has, where they are in the window, and which shortcuts it uses.

So you can make programs of your own, without writing any code. One with only the front and the knobs, for the stage. One with a large editor, for writing modules. One where the list to the left has only your own effects.

| file | what it is |
|---|---|
| `smie.cfg` | **Smie**: the whole program, as an effect. This is also what `build/smie` starts when you don't say anything else |
| `smie_synth.cfg` | **Smie Synth**: the same as an instrument, with a piano |
| `smie_notes.cfg` | **Smie Notes**: the same as a note effect |
| `player.cfg` | **Smie Player**: a list of effects, and the front |
| `player_synth.cfg` | **Smie Player Synth**: a list of instruments, the front, and a piano |
| `text_editor.cfg` | only the editor, for any small text file. Not a plugin |
| `extensions.cfg` | Smie with three extensions that aren't part of the program. Not a plugin |
| `settings.cfg` | not a program: settings that all of them share, see [[Settings]] |
| `keyboards.cfg` | not a program: what the knobs on midi keyboards send, see [[Knobs on your keyboard]] |

## Which files are read, and which one wins

{^config!which one wins}There is **no main config that the others are built on**. Each one is complete. If you leave a line out, Smie uses what is written in the tables below, and not what is in `smie.cfg`.

![Two rules: of configs, one file is used. Of settings, both files are read.](configs)

**For configs, one file is used.** They are in `configs/` in the Smie folder, and in `~/.config/smie/`. If a file with the same name is in both, yours is used, and the other one isn't looked at. So if you copy `smie.cfg` to `~/.config/smie/` and change it, that is what Smie is from now on, also when you get a new version. Delete your copy, and the original is back.

**For `settings.cfg` and `keyboards.cfg`, both files are read.** First the one that comes with Smie, then yours, line by line. So yours only needs the lines that are different.

**A config can have settings too.** `[folders]`, `[export]`, `[libraries]`, `[look]` and `[sound]` can be in a config, and then they count more than `settings.cfg`, for that program only. For example, a config for one project can save its graphs in the folder of the project.

**What you do in the window counts most.** When you drag a panel, choose colors, change a shortcut or choose a sound card, Smie writes it in `~/.local/state/smie/`, in a file named after the `id`. Your config stays as clean as you wrote it. When you change `[layout]` in the config, what you have moved in the window is forgotten, so you see what you wrote. The same goes for the sound, when `[sound]` is changed.

**And on the command line**, `--out`, `--tempo` and the others count more than all of this, for this one time.

## When it is read

When the program starts. In the DAW: when the plugin is put on a track. The *list* of plugins is read when the DAW scans the file, so a new config with `plugin = yes` shows up after the next scan. Most DAWs only scan files that are changed, and `bash install.sh` makes the file look changed.

{^module!when it is read}{^themes!when they are read}Modules, units and themes are different: they are read again as soon as you save them, while everything plays.

## How the file is written

{^config!how it is written}

    # a line, or the end of one, that begins with this is only for people

    [app]                          the name of a part
    name = My tool                 a word, = and the value
    toolbar = "file.new | edit.undo"

- Text can have " around it, and must have it if it has a ` #` in it.
- Yes is `yes`, `true`, `on` or `1`. No is `no`, `false`, `off` or `0`.
- If the same word is there twice, the last one counts.
- A word that Smie doesn't know is left alone. So if something you wrote does nothing, look for a typing mistake first.

## Make your own

{^config!make your own}Copy one of the files in `configs/` to `~/.config/smie/`, with a new file name, and give it a new `name` and `id`:

    # ~/.config/smie/dronebox.cfg

    [app]
    name       = Drone Box
    id         = org.example.dronebox      # must be different from all others, and never change
    plugin     = yes                       # also show it as a plugin in the DAW
    extensions = files edit graph knobs
    start      = examples/other/drone

    [layout]
    root       = split-v graph:* knobs:140

    [keys]
    F2         = file.save

`build/smie --config dronebox` runs it. Run `bash install.sh` again, let the DAW scan, and it is there too, beside the others.

# Config reference

<span id="config-words"></span>All the parts and all the words.

## [app]

{^[app]}What the program is.

| word | if you leave it out | what it does |
|---|---|---|
| `name` {^name!in a config} | the name of the file | the title of the window, and what the DAW calls it |
| `id` {^id!of a config} | none | how the DAW finds the plugin again in a project, and the name of the file where Smie remembers your changes. Never change it when you have used it. Write something nobody else has, like `org.yourname.tool` |
| `plugin` | `no` | `yes`: show it as a plugin in the DAW. It must have an `id` |
| `type` {^type!in a config} | `effect` | `effect`, `instrument` or `notes`. What the plugin is in the DAW, which sound and notes go in and out, and what *New* gives you first. See [[Smie in the DAW]] |
| `extensions` {^extensions!in a config} | all that are built in | the parts it has, with spaces between. See the list below. Your own extensions are written here too |
| `toolbar` {^toolbar} | nothing | actions, as buttons at the top. A `\|` is a line between them. All the names are in [[Actions and shortcuts]] |
| `menu` {^menu} | `yes` | `yes`, `no`, or the names of the menus to show: `Patch Sound View` |
| `tabs` {^tabs} | `yes` | `no`: the panels have no tabs, and stay where they are |
| `status` {^status} | `yes` | `no`: hides the line at the bottom, which tells about what is under the mouse |
| `graphs` {^graphs!in a config} | `all` | `matching`: the list only has graphs that are the same as `type`. The players use it |
| `start` {^start} | an empty graph for the type | the graph in a new window, like `examples/effects/echo`. No `.graph` at the end. Only the first time: after that Smie opens what you had |
| `sound` {^sound!in a config} | `yes` | `no`: it never makes a sound, and doesn't connect to JACK. For editing text |
| `width` | `1100` | how wide the window is the first time, 200 to 8000 |
| `height` | `720` | how high, 150 to 8000 |
| `scale` {^scale!in a config} | `1` | how large everything in the window is, 0.5 to 3. For screens with many small pixels. Later, Ctrl+Plus and Ctrl+Minus change it |

## [layout]

{^[layout]}Where the panels are. It begins with `root`, and each line is a part that is divided into others:

    [layout]
    root       = split-h left:150 middle:* right:230
    left       = tabs modules files
    middle     = split-v main:* bottom:100
    bottom     = tabs log keys
    main       = tabs graph editor code
    right      = tabs inspector knobs

- `split-h` puts them side by side, and `split-v` on top of each other. The size is after the `:`, in points, and `*` is what is left. `2*` is not a word, but `*2` is: it gets twice as much of the rest as `*`.
- `tabs` shows one at a time. A `*` after a name is the one that is shown first: `tabs graph* editor code`.
- A name is a panel, or another line in the same part. You choose the names yourself, except for `root`.

Without `[layout]`, all the panels are tabs beside each other.

**The panels:**

| panel | comes from the extension | what it is |
|---|---|---|
| `graph` | `graph` | the modules and wires |
| `modules` | `graph` | the list of modules and containers |
| `inspector` | `graph` | the values of what is selected, or the plugin itself |
| `knobs` | `knobs` | the knobs of the plugin, and the presets |
| `front` | `front` | the window of the plugin you make |
| `files` | `files` | the graphs you can open |
| `editor` | `text` | the text editor |
| `code` | `code` | the C code that the graph becomes |
| `keys` | `keys` | a piano |
| `log` | `log` | messages |
| `shortcuts` | `shortcuts` | all actions, and their keys |

Extensions you write yourself add their own, like `hello` and `xy`.

## [windows] and [window.1]

{^[windows]}Panels can start in windows of their own. The number is the name of the window, and the four numbers are where it is, how wide and how high:

    [windows]
    1 = 100 100 500 400

    [window.1]
    root = tabs front

The easy way is to drag a tab out of the window. Smie then remembers it without you writing anything.

## [keys]

{^[keys]}Shortcuts. The key first, and then the action:

    [keys]
    F5             = file.export_clap
    Ctrl+Shift+P   = view.front
    Ctrl+Alt+1     = view.graph

Keys are called what is written on them: `A`, `F5`, `Space`, `Enter`, `Escape`, `Delete`, `Tab`, `Page_Up`, `Page_Down`, `Home`, `End`, `Left`, `Right`, `Up`, `Down`, `Plus`, `Minus`. Before them can be `Ctrl+`, `Shift+` and `Alt+`. All actions have a shortcut already if the menus show one, and what is here comes in addition. In the window it is easier: *Shortcuts* in the menu *View*.

## The other parts

`[folders]`, `[export]`, `[libraries]`, `[look]` and `[sound]` are the same as in [[Settings]].

## The extensions that are built in

{^extensions!built in}

| name | what it adds |
|---|---|
| `files` | the panel *files*, New, Open, Save |
| `export` | Export CLAP and Export VST3 |
| `edit` | Undo and Redo |
| `graph` | the panels *graph*, *modules* and *inspector*, and all that has to do with modules and containers |
| `knobs` | the panel *knobs*, and presets |
| `front` | the panel *front*. Without `graph`, it can be used but not changed |
| `code` | the panel *code* |
| `text` | the editor. Together with `graph`, also New module and Edit module |
| `keys` | the piano |
| `log` | the messages |
| `player` | Previous and Next patch |
| `shortcuts` | the list of shortcuts |

If you leave one out, everything it has is gone: panels, menus and keys. So a program without `text` and `graph` can't be used to change anything, and that is the idea with the players.

# The configs that come with Smie

{^configs, all of them}Here they are, all of them, as they are in `configs/`. They are good to copy from.

## smie.cfg

!file configs/smie.cfg

## smie_synth.cfg

The same with a piano, and it is an instrument.

!file configs/smie_synth.cfg

## smie_notes.cfg

No sound, only notes. It starts with an arpeggio.

!file configs/smie_notes.cfg

## player.cfg

{^Smie Player!config}No graph, no editor, no tabs. The menu *Patch* has the presets, and *Previous* and *Next*. The front fills the window.

!file configs/player.cfg

## player_synth.cfg

!file configs/player_synth.cfg

## text_editor.cfg

{^text editor}`build/smie --config text_editor file.txt` is a small editor for any text file. It shows how little is needed.

!file configs/text_editor.cfg

## extensions.cfg

Shows how to use extensions that aren't a part of Smie, see [[Extensions]].

!file configs/extensions.cfg
