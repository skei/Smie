@part Building
@intro Only for those who want to build Smie from the source code, or change it. If you have the zip, everything is built already: skip this part.

# Building Smie

> **Skip this chapter if you have the zip from the releases page.** You can write modules, export plugins and write extensions without ever building Smie itself.

{^building}Reasons to build it yourself: you want the newest changes, your machine is unusual, you want to change something in the program, or you like to know where your programs come from.

## What you need

- Linux, and `gcc` 9 or newer, with `g++`.
- The files for developers from X11, xcb and OpenGL.
- SA_Toolkit2, the library that Smie is made with. It is a repository of its own, and nothing in it has to be built first.

On Debian, Ubuntu and Mint:

    sudo apt install g++ libx11-dev libx11-xcb-dev libxcb1-dev libxcb-util-dev libxcb-image0-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev libxkbcommon-dev libgl-dev

What they are for:

| package | what Smie uses it for |
|---|---|
| `g++` | Smie and SA_Toolkit2 are C++17 |
| `libx11-dev`, `libx11-xcb-dev`, `libxcb1-dev` | windows, the mouse and the clipboard |
| `libxcb-util-dev`, `libxcb-image0-dev`, `libxcb-cursor-dev` | pictures and mouse pointers |
| `libxcb-keysyms1-dev`, `libxcb-xkb-dev`, `libxkbcommon-dev` | what is on the keys of your keyboard |
| `libgl-dev` | everything that is drawn goes through OpenGL |

There is no CMake, no package manager, no submodules and no step that downloads things. JACK isn't in the list, because Smie finds it when it starts, and only if it is there.

## The short version

    git clone https://github.com/skei/SA_Toolkit2
    git clone https://github.com/skei/Smie
    cd Smie
    bash build/compile
    bash install.sh

If you download them as zip files instead, the folders are called `SA_Toolkit2-main` and `Smie-main`, and that is fine too. They must be beside each other. If the toolkit is somewhere else, say where:

    SA_TOOLKIT=~/code/SA_Toolkit2 bash build/compile

It takes a minute or two, and makes four things in `build/`:

| file | what it is |
|---|---|
| `build/smie` | the program, for JACK or PipeWire |
| `build/smie-cli` | the command-line tool. It has no window, and needs neither X11 nor OpenGL |
| `build/smie.clap` | all the CLAP plugins, in one file |
| `build/smie.vst3` | all the VST3 plugins |

## build/compile

{^build/compile}

| you write | what it does |
|---|---|
| `bash build/compile` | builds the four files |
| `bash build/compile install` | and copies `smie.clap` to `~/.clap` |
| `bash build/compile install_vst3` | and copies `smie.vst3` to `~/.vst3` |
| `bash build/compile test` | and runs all the tests |

With `install.sh` there is no need for `install` and `install_vst3`: the links already point at `build/`, so the DAW has the new one as soon as it is built. Take the plugin out of the DAW and put it in again, or start the DAW again, to get it.

These can be written in front of the command:

| word | what it does |
|---|---|
| `SA_TOOLKIT=` | where SA_Toolkit2 is |
| `RELEASE=1` | for giving away: leaves out where your folders are, and takes in the libraries that many people don't have |
| `CXX=` | another compiler |
| `EXTRA=` | more words for the compiler, like `EXTRA="-O0 -g"` when you look for a mistake |
| `LINK=` | more words for the last step, like where libraries are |

## The tests

{^tests}

    bash build/compile test            everything
    bash test/run.sh window            only one part. an unknown name shows them all

They build plugins from the examples and play them, compare samples, click around in a real window (in a display nobody sees, with `Xvfb`), start a small CLAP host and a small VST3 host, and pull the plug at bad moments. If you change something in `src/`, they are the quickest way to find out what else you changed. More about them is in [[Hacking Smie]].

## A zip to give away

{^build/release}

    RELEASE=1 bash build/compile
    bash build/release

This makes `build/smie-0.1.1-linux-x86_64.zip`, with the programs, the plugins, the documents for users, everything Smie reads, and the part of SA_Toolkit2 that exported plugins need. Your own graphs are not in it, but all modules in `modules/` are, also your own, except what is in `modules/own/` and `units/own/`. Try the zip on another machine before others get it.

And only the examples, as plugins for those who don't need Smie itself:

    RELEASE=1 bash build/plugins

{^build/plugins}This makes `build/smie-plugins-0.1.1-linux-x86_64.tar.xz`, with a CLAP and a VST3 of each, a list of what they are, `install.sh`, and `info.sh` for bug reports.

What is worth knowing about giving away programs for Linux:

{^glibc}
- **A program only starts on a Linux that is as new as the one it is built on**, or rather its glibc, the C library. So build on an old one, or use a compiler that has an old glibc with it. The one from conda-forge works: `gxx_linux-64=13` with `sysroot_linux-64=2.17` makes programs that start on nearly everything since 2014.

```
RELEASE=1 CXX=/path/to/bin/x86_64-conda-linux-gnu-g++ EXTRA="-idirafter /path/to/include" \
  LINK="-L/path/to/lib -Wl,--allow-shlib-undefined" bash build/compile
```

- To see which glibc a program needs:

```
objdump -T build/smie | grep -o 'GLIBC_[0-9.]*' | sort -V | tail -1
```

- `RELEASE=1` puts libstdc++, and xcb-cursor, xcb-image, xcb-keysyms, xcb-render-util and xcb-util inside. The last five must be there as `.a` files made with `-fPIC`. If the linker complains about that, build them from their source code with `./configure --enable-static --with-pic`, and say where they are: `LINK=-L/path/to/them`.
- `licenses.txt` has the licenses of what others have made. If you link with something new, write it there too.

## When it doesn't build

| what it says | what to do |
|---|---|
| `sat.h: No such file or directory` | SA_Toolkit2 isn't where Smie looks. Put it beside the Smie folder, or use `SA_TOOLKIT=` |
| `xcb/something.h: No such file` | one of the packages above is missing. `bash install.sh` shows all of them |
| `cannot find -lxcb-util` | the same |
| a long message about templates, with an old gcc | `gcc --version` must be 9 or higher |
| it builds, but the DAW has the old one | the DAW has it open. Take the plugin out, or start the DAW again |
| permission denied | write `bash` in front: some programs lose the mark that says a file can be run |

## This book

{^manual!making it}The book is built from `docs/manual/`, with Python and WeasyPrint:

    pip install weasyprint markdown pillow
    python3 docs/manual/make_manual.py

How it is put together, and what to do when a module is new or changed, is in `docs/manual/README.md`.
