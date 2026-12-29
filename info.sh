#!/bin/bash

# prints what is good to know when something doesn't work. paste it in the bug report: bash info.sh
# there are no names of people or folders in it

cd "$(dirname "$0")" || exit 1

function first { "$@" 2>&1 | head -1; }
function has { command -v "$1" > /dev/null 2>&1; }
function runs { pgrep -x "$1" > /dev/null 2>&1; }

echo '```'
if [ -x build/smie ] && ldd build/smie 2>&1 | grep -q "not found"; then
  echo "smie:     can't start, missing:" $(ldd build/smie | grep "not found" | awk '{ print $1 }')
elif [ -f build/smie ]; then
  bash -c 'build/smie --info' 2>&1 || echo "smie:     --info ended with $?"
else
  echo "smie:     not built"
fi
echo "linux:    $(. /etc/os-release 2> /dev/null && echo "$PRETTY_NAME"), kernel $(uname -r), $(uname -m)"
echo "glibc:    $(first ldd --version)"
echo "gcc:      $(has gcc && first gcc --version || echo missing)"
echo "g++:      $(has g++ && first g++ --version || echo missing)"
TEMP="$(mktemp -d)"
trap 'rm -rf "$TEMP"' EXIT
echo '#include <math.h>
float f(float x) { return sinf(x); }' > "$TEMP/a.c"
echo 'float sinf(float); float f(float x) { return sinf(x); }' > "$TEMP/b.c"
if gcc -shared -fPIC "$TEMP/a.c" -o "$TEMP/a.so" -lm 2> "$TEMP/log"; then echo "compiles: yes"
elif gcc -shared -fPIC -nostdlib "$TEMP/b.c" -o "$TEMP/b.so" -l:libm.so.6 -l:libc.so.6 2> /dev/null; then echo "compiles: only without the files of the system. $(grep -m 1 -oE "(fatal error|cannot find).*" "$TEMP/log")"
else echo "compiles: no. $(grep -m 1 -E "error|cannot|not found" "$TEMP/log" | sed "s#$TEMP/##g")"; fi
echo "cpu:      $(grep -m 1 "model name" /proc/cpuinfo | cut -d: -f2 | xargs), $(nproc) threads"
if has lspci; then lspci | grep -iE "vga|3d|display" | sed 's/^[^:]*:[^:]*: /graphics: /'; fi
echo "desktop:  ${XDG_CURRENT_DESKTOP:-unknown}, ${XDG_SESSION_TYPE:-unknown}"
SOUND=""
for name in pipewire pipewire-pulse wireplumber jackd jackdbus pulseaudio; do if runs $name; then SOUND="$SOUND $name"; fi; done
echo "sound:   ${SOUND:- none of pipewire, jack and pulseaudio is running}"
echo '```'
