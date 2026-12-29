#!/bin/bash

# builds @PREFIX@.clap and @PREFIX@.vst3. needs gcc and SA_Toolkit2.
# if the toolkit is somewhere else:  SA_TOOLKIT=/path/to/SA_Toolkit2 ./build.sh

set -e
cd "$(dirname "$0")"

TOOLKIT="${SA_TOOLKIT:-}"
if [ -z "$TOOLKIT" ]; then TOOLKIT=@TOOLKIT@; fi

if [ ! -f "$TOOLKIT/src/sat.h" ]; then
  echo "can't find SA_Toolkit2 in '$TOOLKIT'. set SA_TOOLKIT to where it is"
  exit 1
fi

# from settings.cfg, or:  OPTIMIZE=-O3 ./build.sh

OPTIMIZE="${OPTIMIZE:-@OPTIMIZE@}"

# libraries that the modules use. the plugin needs them where it is used, too

LINKS="@LINKS@"

# where they can be, besides the usual places. from settings.cfg

FOLDERS=(@LIBRARY_FOLDERS@)
ADVICE="look for a package for developers, often called something with -dev or -devel. if it is in an unusual place, see [libraries] in settings.cfg"

for LIB in $LINKS; do
  if ! gcc -shared -x c /dev/null "${FOLDERS[@]}" $LIB -o link_test.so 2> /dev/null; then
    echo "error: the library ${LIB#-l} isn't installed here, or only a part of it. $ADVICE"
    exit 1
  fi
  rm link_test.so
done

# libraries that pkg-config knows. it says where the files are. the folder of a library in an unusual place is written in the plugin

PACKAGES="@PACKAGES@"
PACKAGE_PATH=@PACKAGE_PATH@
PACKAGE_CFLAGS=""
PACKAGE_LIBS=""

if [ -n "$PACKAGES" ]; then
  if [ -n "$PACKAGE_PATH" ]; then export PKG_CONFIG_PATH="$PACKAGE_PATH${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"; fi
  if ! command -v pkg-config > /dev/null; then echo "error: pkg-config isn't installed, and a module needs it"; exit 1; fi
  for PACKAGE in $PACKAGES; do
    if ! pkg-config --exists "$PACKAGE"; then echo "error: pkg-config can't find the package $PACKAGE, or another one that it needs. $ADVICE"; exit 1; fi
  done
  PACKAGE_CFLAGS="$(pkg-config --cflags $PACKAGES)"
  PACKAGE_LIBS="$(pkg-config --libs $PACKAGES) $(pkg-config --libs-only-L $PACKAGES | sed 's/-L/-Wl,-rpath,/g')"
fi

# the window with the knobs. without it, the host shows its own:  GUI=0 ./build.sh

if [ "${GUI:-1}" = "1" ]; then
  WINDOW="-DSAT_GUI_X11"
  LIBS="-lX11 -lX11-xcb -lxcb -lxcb-util -lxcb-image -lxcb-cursor -lxcb-keysyms -lxkbcommon -lGL -lGLX"
else
  WINDOW="-DSAT_NO_GUI"
  LIBS=""
fi

# for giving it away:  RELEASE=1 ./build.sh   takes in the libraries that many people don't have. then CC, CXX, EXTRA and LINK
# can be another compiler, and more flags for compiling and linking

C_COMPILER="gcc"
CPP_COMPILER="g++"
RELEASE_FLAGS=""
RELEASE_LINK=""
if [ "$RELEASE" = "1" ]; then
  C_COMPILER="${CC:-gcc}"
  CPP_COMPILER="${CXX:-g++}"
  RELEASE_FLAGS="$EXTRA"
  RELEASE_LINK="-static-libstdc++ -static-libgcc $LINK"
  if [ -n "$LIBS" ]; then LIBS="-Wl,-Bstatic -lxcb-cursor -lxcb-render-util -lxcb-image -lxcb-util -lxcb-keysyms -Wl,-Bdynamic -lxcb-render -lxcb-shm -lX11 -lX11-xcb -lxcb -lxkbcommon -lGL -lGLX"; fi
fi

WARNINGS="-Wall -Wno-address -Wno-unknown-pragmas -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-narrowing"
DEFINES="-DSAT_PLUGIN_CLAP $WINDOW -DSAT_LIBRARY -DNDEBUG"

$C_COMPILER -std=c99 $OPTIMIZE $RELEASE_FLAGS -fPIC -fvisibility=hidden -Wall -Wno-unused-variable -Wno-unused-but-set-variable "${FOLDERS[@]}" $PACKAGE_CFLAGS -c @PREFIX@.c -o @PREFIX@.o

$CPP_COMPILER -std=gnu++17 $OPTIMIZE $RELEASE_FLAGS -fPIC -fvisibility=hidden $WARNINGS $DEFINES -fno-exceptions -I. -I"$TOOLKIT/src" \
  -shared -Wl,-Bsymbolic -Wl,--exclude-libs,ALL -Wl,--as-needed -Wl,-z,defs plugin.cpp @PREFIX@.o -o @PREFIX@.clap -pthread "${FOLDERS[@]}" $LINKS $PACKAGE_LIBS $RELEASE_LINK $LIBS -ldl -lrt -lm

strip --strip-unneeded @PREFIX@.clap
rm @PREFIX@.o

# the same library is both. a vst3 plugin is a directory with the library in it

BUNDLE="@PREFIX@.vst3/Contents/$(uname -m)-linux"
mkdir -p "$BUNDLE"
cp @PREFIX@.clap "$BUNDLE/@PREFIX@.so"
