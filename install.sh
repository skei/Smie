#!/bin/bash

# makes links to the plugins, so the daw finds them, and looks for what is missing.
# usage: bash install.sh           links in ~/.clap and ~/.vst3
#        bash install.sh remove    takes them away again

cd "$(dirname "$0")" || exit 1
HERE="$(pwd -P)"

function link {
  # a file that isn't a link is kept, with .old after the name
  local from="$HERE/build/$1" to="$2/$1"
  mkdir -p "$2" || return 1
  if [ -e "$to" ] && [ ! -L "$to" ]; then
    if [ -e "$to.old" ]; then echo "$to is there already, and so is $to.old. move them away first"; return 1; fi
    mv "$to" "$to.old" && echo "there was a $1 already. it is $to.old now"
  fi
  ln -sfn "$from" "$to" && echo "$to -> $from"
}

if [ "$1" = "remove" ]; then
  for file in ~/.clap/smie.clap ~/.vst3/smie.vst3; do [ -L "$file" ] && rm "$file" && echo "removed $file"; done
  exit 0
fi

if [ ! -f build/smie.clap ] || [ ! -d build/smie.vst3 ]; then echo "there is nothing in build/. see BUILD.md"; exit 1; fi

chmod +x build/smie build/smie-cli       # some programs lose this when they unpack a zip
touch build/smie.clap                    # so the daw looks at it again
link smie.clap ~/.clap
link smie.vst3 ~/.vst3

# libraries that the program needs

MISSING="$(ldd build/smie 2>&1 | grep "not found")"
if [ -n "$MISSING" ]; then echo; echo "smie can't start, because this is missing on your machine:"; echo "$MISSING"; fi

# compilers

echo
TEMP="$(mktemp -d)"
trap 'rm -rf "$TEMP"' EXIT

echo '#include <math.h>
float f(float x) { return sinf(x); }' > "$TEMP/a.c"
if gcc -shared -fPIC "$TEMP/a.c" -o "$TEMP/a.so" -lm 2> /dev/null; then echo "gcc: ok"
elif echo 'float sinf(float); float f(float x) { return sinf(x); }' > "$TEMP/a.c" && gcc -shared -fPIC -nostdlib "$TEMP/a.c" -o "$TEMP/a.so" -l:libm.so.6 -l:libc.so.6 2> /dev/null; then
  echo "gcc: enough to play. the files for programming in c are missing (like math.h), and smie uses its own instead"
else
  if command -v gcc > /dev/null 2>&1; then echo "gcc is there, but can't make programs, so a part of it is missing. smie needs it for all sound. install it with one of these:"
  else echo "gcc is missing. smie needs it for all sound. install it with one of these:"; fi
  echo "  Debian, Ubuntu, Mint    sudo apt install build-essential"
  echo "  Arch, Manjaro           sudo pacman -S base-devel"
  echo "  Fedora                  sudo dnf install gcc gcc-c++"
fi

echo '#include <X11/Xlib-xcb.h>
#include <xcb/xcb_util.h>
#include <xcb/xcb_image.h>
#include <xcb/xcb_cursor.h>
#include <xcb/xcb_keysyms.h>
#define explicit explicit_
#include <xcb/xkb.h>
#undef explicit
#include <xkbcommon/xkbcommon.h>
#include <GL/glx.h>
int main() { return 0; }' > "$TEMP/b.cpp"
if g++ "$TEMP/b.cpp" -o "$TEMP/b" -lX11 -lX11-xcb -lxcb -lxcb-util -lxcb-image -lxcb-cursor -lxcb-keysyms -lxkbcommon -lGL -lGLX 2> /dev/null; then echo "for exporting plugins: ok"
else
  echo "for exporting plugins, something more is needed. the rest of smie works without it. install it with one of these:"
  echo "  Debian, Ubuntu, Mint    sudo apt install build-essential libx11-dev libx11-xcb-dev libxcb1-dev libxcb-util-dev libxcb-image0-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev libxkbcommon-dev libgl-dev"
  echo "  Arch, Manjaro           sudo pacman -S gcc libx11 libxcb xcb-util xcb-util-image xcb-util-cursor xcb-util-keysyms libxkbcommon libglvnd"
  echo "  Fedora                  sudo dnf install gcc-c++ libX11-devel libxcb-devel xcb-util-devel xcb-util-image-devel xcb-util-cursor-devel xcb-util-keysyms-devel libxkbcommon-devel libglvnd-devel"
fi

echo
echo "to start it without a daw: $HERE/build/smie"
