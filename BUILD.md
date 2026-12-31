# Building Smie

This is for those who want to build Smie from the source code, or change it. To use it, see [README.md](README.md).

Needs Linux, gcc 9 or newer, and SA_Toolkit2, which is a repository of its own. Put them beside each other:

    git clone https://github.com/skei/SA_Toolkit2
    git clone https://github.com/skei/Smie
    cd Smie

If you download them as zip files instead, the folders are called `SA_Toolkit2-main` and `Smie-main`, and that is fine too. If the toolkit is somewhere else, let `SA_TOOLKIT` say where.

The toolkit needs the files for developers from X11, xcb and OpenGL.
On Debian and Ubuntu:

    sudo apt install g++ libx11-dev libx11-xcb-dev libxcb1-dev libxcb-util-dev libxcb-image0-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev libxkbcommon-dev libgl-dev

Then:

    bash build/compile                  builds build/smie, build/smie-cli, build/smie.clap and build/smie.vst3
    bash build/compile install          and copies smie.clap to ~/.clap
    bash build/compile install_vst3     and copies smie.vst3 to ~/.vst3
    bash build/compile test             and runs all tests

Smie looks for its folder, with `modules/`, `configs/` and the others, in this order: `SMIE_HOME`, then the folder the program or plugin is in (links are followed), and then where it was built.
So a copy in `~/.clap` still finds this folder, until you move it. Then build it again.

SA_Toolkit2 is needed for exporting plugins too. The order is: `SA_TOOLKIT`, `toolkit/` in the Smie folder, and then where it was when Smie was built.

## A zip to give away

    RELEASE=1 bash build/compile
    bash build/release

This makes `build/smie-0.1.1-linux-x86_64.zip`. The version is in `src/core/smie_version.h`. In it are the programs, the plugins, the documents for users, everything Smie reads, and the part of SA_Toolkit2 that exported plugins need, so people can export without having it.
Your own graphs are not in it, but all modules in `modules/` and units in `units/` are, also your own. Only `modules/own/` and `units/own/` are left out. Try the zip on another machine before others get it.

And only the examples, as plugins for those who don't need Smie itself:

    RELEASE=1 bash build/plugins

This makes `build/smie-plugins-0.1.1-linux-x86_64.tar.xz`, with a CLAP and a VST3 of each, a list of what they are, `install.sh`, and `info.sh` for bug reports. `RELEASE=1 ./build.sh` in the folder of an exported plugin does the same for that one.

- `RELEASE=1` leaves out where your folders are, and takes in the libraries that many people don't have: libstdc++, and xcb-cursor, xcb-image, xcb-keysyms, xcb-render-util and xcb-util.
  The last five must be there as `.a` files made with `-fPIC`. If the linker complains about that, build them from their source code with `./configure --enable-static --with-pic`, and say where they are: `LINK=-L/path/to/them`
- **A program only starts on a Linux that is as new as the one it is built on**, or rather its glibc. So build on an old one, or use a compiler that has an old glibc with it.
  The one from conda-forge works: `gxx_linux-64=13` with `sysroot_linux-64=2.17` makes programs that start on nearly everything since 2014. With `CXX`, `EXTRA` and `LINK` you say which compiler, and where the files from X11 and OpenGL are:

      RELEASE=1 CXX=/path/to/bin/x86_64-conda-linux-gnu-g++ EXTRA="-idirafter /path/to/include" \
        LINK="-L/path/to/lib -Wl,--allow-shlib-undefined" bash build/compile

  See which glibc a program needs with `objdump -T build/smie | grep -o 'GLIBC_[0-9.]*' | sort -V | tail -1`
- `licenses.txt` has the licenses of what others have made. If you link with something new, write it there too
- People still need `gcc` to use Smie, and more to export plugins. `install.sh` tells them

## Folders

| | |
|---|---|
| `src/graph/` | the core: module files, graph files, code generation. No GUI |
| `src/export/`, `templates/` | what an exported plugin is made from |
| `src/front/` | the window of an exported plugin. The same code draws the front in Smie |
| `src/vst3/` | makes a CLAP plugin into a VST3 plugin too. `vst3_c_api.h` is from Steinberg, with its own license |
| `src/live/` | compiles a graph and plays it, and swaps to a new one without clicks. No GUI |
| `src/core/` | configs, actions, layout, text editing. No GUI |
| `src/app/` | the document, the window, and Smie as a plugin |
| `src/extensions/` | the parts a config can choose from: panels and actions |
| `src/standalone/` | Smie as a program, and JACK |
| `src/cli/` | the command-line tool |
| `src/api/`, `extensions/` | what an extension can use, and the extensions |
| `configs/` | one file for each program |
| `themes/` | the colors, for Smie (*Colors* in the menu View) and for the front of a plugin (*Colors* in the inspector). Copy `dark.cfg` to make your own |
| `pictures/` | for knobs and backgrounds on the front. `make_pictures.py` made them, and can make them again in other colors |
| `sounds/` | sound files (.wav, .flac or .aiff) for `sampler`, `convolution` and other modules |
| `modules/`, `containers/`, `graphs/` | modules, containers, and your own graphs |
| `units/` | C functions that several modules use |
| `examples/` | graphs to learn from: `instruments/`, `effects/`, and `other/` for note effects and the ones that play by themselves |
| `test/` | run with `bash build/compile test`. `bash test/run.sh window` runs only one part, and an unknown name shows them all |
| `build/` | `compile`, `release` and `plugins`, and what they make |
| `docs/` | for the ones who use Smie, or make modules. `docs/internal/` has the plan, progress and decisions, and isn't given away |
