# Folders and files

## The Smie folder

{^folders}Everything Smie reads is in its own folder. All of it is there to be looked at, copied and changed.

| folder | what is in it |
|---|---|
| `build/` | the programs: `smie`, `smie-cli`, `smie.clap` and `smie.vst3`. In the source code, also the scripts that build them |
| `modules/` | the modules (`.mod`). The ones you make are saved here too, unless you say something else |
| `units/` | C functions that several modules share (`.h`), see [[Units]] |
| `containers/` | containers that can be used in all graphs. They are graphs with one container in them |
| `graphs/` | your own graphs. Empty to begin with |
| `examples/` | graphs to play and to learn from: `instruments/`, `effects/` and `other/`, which has note effects and things that play by themselves |
| `templates/` | what a new exported plugin is made from (`templates/clap/`). Your own graphs here show up in the menu *New* |
| `sounds/` | sound files (.wav, .flac, .aiff) for `sampler`, `convolution`, `wavetable_file` and others. Put yours here, or in a folder of your own |
| `pictures/` | knobs, switches and backgrounds for the front of plugins. `make_pictures.py` made most of them, and can make them again in other colors |
| `themes/` | colors: `dark`, `light`, `warm` and `track` |
| `configs/` | the programs that Smie can be, and the two files with settings, see [[Configs]] |
| `extensions/` | extensions that aren't a part of the program, with source code: `hello`, `xy` and `c_code` |
| `export/` | the source code of the plugins you export, one folder for each |
| `docs/` | this book, and shorter texts about the same |
| `src/` | the source code of Smie itself. Not in the zip |
| `test/` | the tests. Not in the zip |
| `toolkit/` | only in the zip: the part of SA_Toolkit2 that exported plugins are built with |

In the folder itself are `README.md`, `BUILD.md`, `LICENSE`, `licenses.txt` (what others have made), `install.sh`, and `info.sh`, which tells what kind of machine you have, for bug reports.

## The files in your home folder

{^folders!in your home folder}Smie follows the rules that most Linux programs do. If you have set `XDG_CONFIG_HOME`, `XDG_STATE_HOME` or `XDG_CACHE_HOME`, it uses those.

| folder | what is in it | can you delete it? |
|---|---|---|
| `~/.config/smie/` | what *you* have decided: `settings.cfg`, `keyboards.cfg`, your own configs, and `extensions/` with your own extensions. Smie writes here only when it learns a midi keyboard | no, it is yours |
| `~/.local/state/smie/` | what Smie remembers: where the panels are, the shortcuts you changed, which sound card, and what was open. One file for each program, named after its id | yes. Then everything looks as the first time |
| `~/.local/state/smie/unsaved/` | texts you haven't saved, so they come back after a crash | yes, if you don't want them back |
| `~/.local/state/smie/deleted/` | modules and graphs you have deleted in the window. They are moved here, and not thrown away | yes |
| `~/.cache/smie/extensions/` | extensions that are compiled | yes. They are compiled again |
| `~/.clap/` and `~/.vst3/` | the plugins, for the DAW | |

While it plays, the C code of the graph is in a temporary folder in `/tmp`, called `smie_` and some letters. It is taken away at once when it is compiled.

## How Smie finds its folder

{^SMIE_HOME}It tries these, one after the other, and takes the first one with `configs/smie.cfg` and `modules/` in it:

1. what `SMIE_HOME` says, if it is set
2. the folder the program or plugin is in, and the ones above it. Links are followed to the real file first
3. where it was built

`build/smie --help files` tells which files are read, and where.

SA_Toolkit2, which is needed for exporting, is found this way: {^SA_TOOLKIT}what `SA_TOOLKIT` says, then `toolkit/` in the Smie folder, then where it was when Smie was built, and then a folder called `SA_Toolkit2` or `SA_Toolkit2-main` beside the Smie folder.

## Your own files somewhere else

When you save a module or a graph, it goes into the Smie folder. That is the simplest, but it gets mixed with what came with Smie. To keep them apart, copy `configs/settings.cfg` to `~/.config/smie/settings.cfg`, take away the `#` in front of the lines, and write where you want them:

    [folders]
    modules    = ~/smie/modules
    units      = ~/smie/units          # beside your modules, if this isn't here
    containers = ~/smie/containers
    sounds     = ~/smie/sounds
    pictures   = ~/smie/pictures
    graphs     = ~/smie/graphs
    export     = ~/smie/export

The modules that come with Smie are still there. If you change one of them, your version is saved in *your* folder and used instead, and the old one stays as it was. Take yours away, and the old one is back.

This is a good thing to do on the first day. Then a new version of Smie is only a new folder, and `~/smie` is something you can take a backup of, or have in git.

### Folders for modules and graphs

{^folders!in modules/}{^modules!in folders}With many modules, you can make folders in `modules/`, and folders in those. A module can be moved while Smie runs, and the graphs that use it still work, because a graph only knows its name.

- Each folder is a group of its own in the list of modules, after the others, and a folder in a folder is a group in that group. If the folder has the name of a group that is there already, like `effects`, the modules are in that one.
- **Move to**, in the menu of the right button on a module of yours, moves it, also to a new folder. Write `old/drums` to get a folder in a folder.
- `graphs/` works the same way, and is a tree in the panel *Files*.
- To turn a folder off, put a dot in front of its name: `.old`.
- A folder can be a link to one somewhere else.
- If two modules have the same name, Smie says so. The one that isn't in a folder is used, or else the first.
- `modules/own/` and `units/own/` in the Smie folder are left out of git, and of the zip.

## The kinds of files

| ends with | what it is | explained in |
|---|---|---|
| `.mod` | a module | [[Writing modules]] |
| `.h` in `units/`, or beside a module | a unit: C functions for several modules | [[Units]] |
| `.graph` | a graph, a container, or a template | [[The graph file]] |
| `.cfg` in `configs/` | a config, or settings | [[Configs]], [[Settings]] |
| `.cfg` in `themes/` | colors | [[Themes]] |
| `.session` | what is open in Smie when it is a program of its own | [[Smie without a DAW]] |
| `.clap`, `.vst3` | plugins | [[From graph to plugin]] |

All of them but the plugins are text. If you ever lose Smie, you can still read everything you have made.
