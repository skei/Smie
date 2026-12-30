# The command line

{^command line}Two programs are in `build/`: `smie` with a window, and `smie-cli` without.

## smie

!command build/smie --help

Some that are good to know:

    build/smie                                    goes on where you were
    build/smie examples/other/drone.graph         opens a graph
    build/smie --config player_synth              only for playing
    build/smie --name Bass --session bass.smie    its own name in JACK, and its own file for what is open
    build/smie --out Scarlett --midi-in none      a part of the name is enough
    build/smie --tempo 96 --transport own         without a DAW

`build/smie --help config` and `--help settings` are short versions of the last chapters, for when you don't have this book.

## smie-cli

{^smie-cli}Everything that has to do with files and plugins, for scripts, and for machines without a screen.

| you write | what it does |
|---|---|
| `smie-cli export my.graph` | makes the code and the plugins, CLAP and VST3, in `export/` |
| `smie-cli export my.graph --target c` | only the C code |
| `smie-cli export my.graph --no-build` | writes the source code of the plugin, but doesn't compile it |
| `smie-cli export my.graph --out folder` | in another folder |
| `smie-cli check my.graph` | finds mistakes, without building anything |
| `smie-cli modules` | all modules and their pins, as text |
| `smie-cli module-list` | the same, as a document with tables |
| `smie-cli --version` | the version |

`--modules folder` uses modules from another place, and `--toolkit folder` another SA_Toolkit2.

All your graphs at once:

    for f in graphs/*.graph; do build/smie-cli export "$f" || echo "$f failed"; done

It answers with 0 when everything went well, and something else when not, so it can be used in scripts and in tests.

!command build/smie-cli --help

## The environment

{^environment variables}

| word | what it does |
|---|---|
| `SMIE_HOME` | where the Smie folder is |
| `SA_TOOLKIT` | where SA_Toolkit2 is |
| `XDG_CONFIG_HOME`, `XDG_STATE_HOME`, `XDG_CACHE_HOME` | other places than `~/.config`, `~/.local/state` and `~/.cache` |
| `JACK_DEFAULT_SERVER` | which JACK server to use |
| `LIBGL_ALWAYS_SOFTWARE=1` | draw without the graphics card. For finding out if a strange picture is the driver's fault |
| `GUI=0` | for `build.sh` in the folder of an exported plugin: makes it without a window |
