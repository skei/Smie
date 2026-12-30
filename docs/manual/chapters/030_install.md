# Installing Smie

## What you need

{^requirements}
- A 64-bit Linux, on an ordinary PC (x86-64). It has been tried on Ubuntu 20.04, Mint 20 and Mint 22.
- X11, or Wayland with XWayland, which nearly all desktops have.
- OpenGL 3.2 or newer. Old laptops are fine, and it works without a graphics card too, only slower.
- **`gcc`**, because Smie compiles your graph while you work. No other compiler, and no other tools.
- A DAW with CLAP or VST3 (Bitwig, REAPER, Ardour, Qtractor and others), or JACK or PipeWire if you want to use Smie by itself.

To *export* plugins you need a little more, see below. Plugins that others have made with Smie need none of this.

## With the zip

{^installing}This is for everybody who only wants to use it.

1. Get the zip from <https://github.com/skei/Smie/releases>.
2. Unpack it where it can stay. Your home folder is a good place. The folder isn't only for installing: the modules, the examples and the program itself are used from there.
3. Open a terminal in that folder, and write:

```
bash install.sh
```

It says what it does, and if something is missing, it tells the name of the package for Debian, Ubuntu, Mint, Arch, Manjaro and Fedora. Start the DAW again, or ask it to look for new plugins, and there are five:

| plugin | what it is |
|---|---|
| **Smie** | the whole program, as an effect. It starts as a wire from in to out |
| **Smie Synth** | the whole program, as an instrument. It starts with a synth you can play |
| **Smie Notes** | the whole program, as a note effect, for the instrument after it |
| **Smie Player** | only for playing: a list of effects, and the front of the one you choose |
| **Smie Player Synth** | the same with instruments |

Without a DAW, `build/smie` starts it.

## With the source from GitHub

The green button on GitHub gives you the source code, and not a program. Then you must build it first, see [[Building Smie]]. It is three commands. Afterwards `install.sh` works the same way.

## What install.sh does

{^install.sh}Not much, and nothing you can't do yourself. It never asks for a password, and changes nothing outside of `~/.clap` and `~/.vst3`.

1. It makes a link from `~/.clap/smie.clap` to `build/smie.clap` in the Smie folder, and one from `~/.vst3/smie.vst3` to `build/smie.vst3`. The two folders are made if they aren't there. If there is a real file with that name already, and not a link, it is kept, with `.old` after the name.
2. It makes sure that `build/smie` and `build/smie-cli` can be started, because some programs lose that when they unpack a zip.
3. It *touches* `smie.clap`, so the DAW sees a new file and looks at it again.
4. It looks for libraries that are missing.
5. It tries to compile two very small programs: one to see if `gcc` works, and one to see if you can export plugins.

`bash install.sh remove` takes away the two links, and nothing else.

## Without install.sh

{^installing!by hand}{^symlinks}Smie needs only one thing from you: that the DAW finds the plugin, and that the plugin finds its folder. When the DAW opens a *link*, Smie follows the link back to where the real file is, and looks for its folder from there. So a link is the best way.

    mkdir -p ~/.clap ~/.vst3
    ln -s /path/to/Smie/build/smie.clap ~/.clap/smie.clap
    ln -s /path/to/Smie/build/smie.vst3 ~/.vst3/smie.vst3

**Plugins on another disk, or in a folder of your own.** Many have their plugins somewhere else, with links in the folder the DAW looks in. It is the same: make the link in *that* folder. Links to links are fine.

    ln -s /path/to/Smie/build/smie.clap /my/plugins/smie.clap

And to have what you *export* go there too, write it in `~/.config/smie/settings.cfg`:

    [folders]
    clap = /my/plugins
    vst3 = /my/plugins

**Copying the plugin** instead of making a link works too, if Smie is built on the same machine: the plugin remembers where it was built. If you copy one from the zip, it can't know where the folder is. Then `SMIE_HOME` must say it, and the DAW must be started so that it sees it:

    SMIE_HOME=/path/to/Smie bitwig-studio

For a DAW that you start from a menu on the desktop, put the line `SMIE_HOME=/path/to/Smie` in the file `~/.config/environment.d/smie.conf`, and log in again. That works on most systems with systemd. A link is less trouble.

**For all users of the machine**, make the links in `/usr/lib/clap` and `/usr/lib/vst3`. The Smie folder can then be in `/opt`. Smie can't save your modules and graphs there, so give everybody a `settings.cfg` with folders of their own, see [[Settings]].

**A place in the menu of the desktop.** Smie doesn't make one by itself. This file does it, as `~/.local/share/applications/smie.desktop`:

    [Desktop Entry]
    Type=Application
    Name=Smie
    Exec=/path/to/Smie/build/smie
    Categories=AudioVideo;Audio;
    Terminal=false

With `--config smie_synth` or `--config player_synth` after `Exec`, and other names, you can have one for each.

## To export plugins

{^export!what is needed}Exporting needs `g++`, and the files for developers from X11 and OpenGL. On Debian, Ubuntu and Mint:

    sudo apt install build-essential libx11-dev libx11-xcb-dev libxcb1-dev libxcb-util-dev libxcb-image0-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev libxkbcommon-dev libgl-dev

On Arch and Manjaro:

    sudo pacman -S gcc libx11 libxcb xcb-util xcb-util-image xcb-util-cursor xcb-util-keysyms libxkbcommon libglvnd

On Fedora:

    sudo dnf install gcc-c++ libX11-devel libxcb-devel xcb-util-devel xcb-util-image-devel xcb-util-cursor-devel xcb-util-keysyms-devel libxkbcommon-devel libglvnd-devel

`bash install.sh` says "for exporting plugins: ok" when it is all there. SA_Toolkit2 is needed too, and the part of it that plugins use is in the zip, in `toolkit/`.

## Moving it, updating it, removing it

{^updating}{^uninstalling}
- **If you move the folder**, run `bash install.sh` again, because the links point to the old place.
- **A new version:** unpack it *beside* the old one, and run `bash install.sh` there. The links now go to the new one. Your DAW projects still work, because the plugins have the same ids. If your own modules and graphs were saved inside the old Smie folder, copy them over: they are in `modules/`, `graphs/` and `containers/`. It is easier to have them in a folder of your own from the first day, see [[Settings]].
- **To remove it:** `bash install.sh remove`, and delete the folder. What Smie remembers is in `~/.local/state/smie`, `~/.cache/smie` and `~/.config/smie`, and can be deleted too. Plugins you have exported are in `~/.clap` and `~/.vst3`, and still work.
