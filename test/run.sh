#!/bin/bash

# usage: test/run.sh               all tests, several at the same time
#        test/run.sh window live   only these parts

# everything is written to temporary directories.
# needs SA_Toolkit2 (beside this project, or in SA_TOOLKIT).
# tcc, clap-validator, validator (from the VST3 SDK, or in VST3_VALIDATOR), Xvfb, xdotool, xclip and jackd are used if they are there.

PARTS="code modules live plugin window files panels front play extension export programs"

cd "$(dirname "$0")/.."
TOOLKIT="${SA_TOOLKIT:-$PWD/../SA_Toolkit2}"
TEMP=$(mktemp -d)
XVFB=
trap '[ -z "$XVFB" ] || kill $XVFB; rm -rf "$TEMP"' EXIT
FAILED=0

function fail { echo "FAILED: $1"; FAILED=1; }

# without a name, or with more than one: each part is a process of its own, with its own directory and screen

if [ $# != 1 ]; then
  for part in ${@:-$PARTS}; do
    case $part in export|programs) wait;; esac            # export keeps the whole machine busy, and programs types fast: it loses letters then
    while [ $(jobs -rp | wc -l) -ge $(nproc) ]; do sleep 0.2; done
    ( bash test/run.sh $part > "$TEMP/$part.txt" 2>&1; result=$?; sed "s/^/$part: /" "$TEMP/$part.txt"; [ $result = 0 ] || echo "$part" >> "$TEMP/failed" ) &
  done
  wait
  if [ -s "$TEMP/failed" ]; then echo "FAILED: $(tr '\n' ' ' < "$TEMP/failed")"; exit 1; fi
  echo "all ok"
  exit 0
fi

#----------------------------------------------------------------------

# used by more than one part

function prepare_hosts {
  g++ -std=c++17 -O1 -Wall -I"$TOOLKIT/src/extern" -I"$TOOLKIT/src" test/smie_host.cpp -o "$TEMP/smie_host" -ldl || exit 1
  VALIDATOR="$TOOLKIT/tools/clap-validator"
  [ -d "$VALIDATOR" ] && VALIDATOR="$VALIDATOR/clap-validator"
  [ -x "$VALIDATOR" ] || VALIDATOR=$(command -v clap-validator)
  g++ -std=c++17 -O1 -Wall -Isrc test/smie_vst3_host.cpp -o "$TEMP/smie_vst3_host" -pthread -ldl -lX11 || exit 1
  VST3_VALIDATOR="${VST3_VALIDATOR:-$(command -v validator)}"
  [ -n "$VST3_VALIDATOR" ] || echo "skipped: the vst3 validator was not found"
  function validate_vst3 {
    [ -n "$VST3_VALIDATOR" ] || return
    local said="$TEMP/validator$BASHPID.txt"              # more than one can run at the same time
    "$VST3_VALIDATOR" "$1" > "$said" 2>&1 || { fail "vst3 validator $1"; cat "$said"; }
    grep "tests passed" "$said" | tail -n 1
  }
}

# a library that modules can link to

function prepare_library {
  mkdir -p "$TEMP/lib"
  gcc -std=c99 -Wall -Wextra -O1 -fPIC -c test/library/smietest.c -o "$TEMP/lib/smietest.o" && ar rcs "$TEMP/lib/libsmietest.a" "$TEMP/lib/smietest.o" || exit 1
  export LIBRARY_PATH="$TEMP/lib" C_INCLUDE_PATH="$PWD/test/library" SMIETEST_LOG="$TEMP/library.txt"

  # and the same as two others, that only settings.cfg knows where are. one has a file for pkg-config

  mkdir -p "$TEMP/odd place" "$TEMP/odd/include/smieodd-2" "$TEMP/odd/lib/pkgconfig"
  cp test/library/smietest.h "$TEMP/odd place/smieplace.h"
  cp test/library/smietest.h "$TEMP/odd/include/smieodd-2/smieodd.h"
  gcc -std=c99 -O1 -fPIC -shared -Itest/library test/library/smietest.c -o "$TEMP/odd place/libsmieplace.so" || exit 1
  gcc -std=c99 -O1 -fPIC -shared -Itest/library test/library/smietest.c -o "$TEMP/odd/lib/libsmieodd.so" || exit 1
  echo "Name: smieodd
Description: a test
Version: 2
Cflags: -I$TEMP/odd/include/smieodd-2
Libs: -L$TEMP/odd/lib -lsmieodd" > "$TEMP/odd/lib/pkgconfig/smieodd.pc"
  echo "Name: smieneeds
Description: another test
Version: 1
Requires: smie_isnt_here" > "$TEMP/odd/lib/pkgconfig/smieneeds.pc"
  export SMIETEST_FOLDERS="$TEMP"
}

function prepare_home {
  # everything that is written goes to a copy
  cp -r sounds pictures modules units examples templates configs extensions themes licenses.txt "$TEMP/" && mkdir -p "$TEMP/home" "$TEMP/src" && cp -r src/vst3 src/front src/api src/core "$TEMP/src/" && mkdir "$TEMP/src/app" && cp src/app/smie_keyboard.h "$TEMP/src/app/"
  export SMIE_HOME="$TEMP" SA_TOOLKIT="$TOOLKIT" HOME="$TEMP/home"
  unset XDG_CONFIG_HOME XDG_STATE_HOME
}

function prepare_screen {
  command -v Xvfb >/dev/null && command -v xdotool >/dev/null || { echo "skipped: the window needs Xvfb and xdotool"; exit 0; }
  g++ -std=c++17 -O1 -Wall -I"$TOOLKIT/src/extern" -I"$TOOLKIT/src" test/smie_window_host.cpp -o "$TEMP/smie_window_host" -pthread -ldl -lX11 || exit 1
  Xvfb -displayfd 3 -noreset -screen 0 1280x900x24 3> "$TEMP/display" 2>/dev/null &
  XVFB=$!
  for i in $(seq 50); do [ -s "$TEMP/display" ] && break; sleep 0.1; done
  export DISPLAY=":$(cat "$TEMP/display")"
}

#----------------------------------------------------------------------

function part_code {
  # the graph core

  g++ -std=c++17 -g -Wall -Wextra -fsanitize=address,undefined -Isrc test/smie_test.cpp -o "$TEMP/smie_test" || exit 1
  "$TEMP/smie_test" modules examples "$TEMP" || FAILED=1

  # configs, actions, layout, text editing

  g++ -std=c++17 -g -Wall -Wextra -fsanitize=address,undefined -Isrc test/smie_core_test.cpp -o "$TEMP/smie_core_test" -ldl || exit 1
  "$TEMP/smie_core_test" || FAILED=1

  # the generated c code

  for f in live all synth_live lead_live container_live fast_live switch_live choice_live order_live copies_live; do gcc -std=c99 -Wall -Werror -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function -c "$TEMP/$f.c" -o "$TEMP/$f.o" || fail "$f.c"; done
  gcc -std=c99 -c "$TEMP/broken.c" -o "$TEMP/broken.o" 2>&1 | grep -q "broken.mod:5:" || fail "errors should point at the .mod file"

  build/smie-cli export examples/effects/echo.graph --target c --out "$TEMP/c" >/dev/null || fail "export c"
  build/smie-cli export examples/other/show.graph --target c --out "$TEMP/show_c" >/dev/null || fail "export c with pictures"
  cmp "$TEMP/show_c/pictures/record.png" pictures/record.png || fail "the picture beside the c code"
  gcc -std=c99 -O2 -Wall -Wextra -Werror -Wno-unused-but-set-variable -c "$TEMP/show_c/smie_show.c" -o "$TEMP/show_c/show.o" || fail "the code with pictures"

  [ "$(build/smie-cli --version)" = "smie $(grep "define SMIE_VERSION" src/core/smie_version.h | cut -d'"' -f2)" ] || fail "the version"
  bash -n install.sh && bash -n info.sh && bash -n build/release || fail "a script"

  # a script from reaper, made into a module

  if command -v python3 > /dev/null; then
    mkdir -p "$TEMP/script"
    python3 tools/jsfx_to_mod.py test/script.jsfx --out "$TEMP/script" --name old_script > /dev/null || fail "jsfx_to_mod.py"
    printf 'smie-graph 17\nplugin name "Script"\nplugin type effect\nnode in audio_in 0 0\nnode old old_script 0 100\nnode out audio_out 0 200\nwire in.left old.left\nwire in.right old.right\nwire old.left_out out.left\nwire old.right_out out.right\n' > "$TEMP/script/script.graph"
    build/smie-cli export "$TEMP/script/script.graph" --modules "$TEMP/script" --target c --out "$TEMP/script/c" > /dev/null && gcc -std=c99 -Wall -Werror -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function -c "$TEMP/script/c/"*.c -o "$TEMP/script/script.o" || fail "a script from reaper"
  fi

  # is docs/module-list.md as new as the modules? only a note, because you may have changed some of them

  build/smie-cli module-list > "$TEMP/module-list.md" && grep -q '^| `ladder` | a warm .*[*][*]cutoff[*][*] 1000 Hz (20 to 18000)' "$TEMP/module-list.md" || fail "module-list"
  cmp -s "$TEMP/module-list.md" docs/module-list.md || echo "note: docs/module-list.md is not the same as the modules. to make it again: build/smie-cli module-list > docs/module-list.md"

  mkdir -p "$TEMP/newer/templates/clap" && cp -r modules units src templates "$TEMP/newer/" && echo '#if @FROM_LATER@' > "$TEMP/newer/templates/clap/plugin.cpp"
  sed 's/^smie-graph .*/smie-graph 10/; s/^\(knob .*"Second saw"\)/\1 show whole/' examples/instruments/synth.graph > "$TEMP/whole.graph"
  build/smie-cli export "$TEMP/whole.graph" --target c --out "$TEMP/whole" >/dev/null && gcc -std=c99 -Wall -Werror -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function -c "$TEMP/whole/"*.c -o "$TEMP/whole.o" || fail "a knob with whole numbers"
  grep -q '{ "Second saw".*, 96, 1, "" }' "$TEMP/whole/"*.c || fail "a knob with whole numbers, in c"
  SMIE_HOME="$TEMP/newer" build/smie-cli export examples/effects/echo.graph --toolkit "$TOOLKIT" --out "$TEMP/c2" 2>&1 | grep -q "build smie again" || fail "a template that is newer than smie"

  function sound {
    local name=$1; shift
    "$@" -I"$TEMP/c" test/smie_sound.c "$TEMP/c/smie_echo.c" -o "$TEMP/sound_$name" -lm && "$TEMP/sound_$name" "$TEMP/$name.raw" || fail "sound with $name"
  }
  sound gcc_debug  gcc -std=c99 -pedantic -Wall -Wno-unused-but-set-variable -g -fsanitize=address,undefined
  sound gcc        gcc -std=c99 -O2
  cmp "$TEMP/gcc_debug.raw" "$TEMP/gcc.raw" || fail "optimizing changed the sound"
  g++ -std=c++11 -fsyntax-only -x c++ "$TEMP/c/smie_echo.h" || fail "the header can't be used from c++"
  if command -v tcc >/dev/null; then
    sound tcc tcc
    cmp "$TEMP/tcc.raw" "$TEMP/gcc.raw" || fail "tcc and gcc sound different"
    tcc -c "$TEMP/all.c" -o "$TEMP/all_tcc.o" || fail "tcc all.c"
  else echo "skipped: tcc is not installed"; fi
}

function part_modules {
  # what each module does to the sound

  g++ -std=c++17 -O1 -g -Wall -Isrc test/smie_module_test.cpp -o "$TEMP/smie_module_test" -pthread -ldl || exit 1
  "$TEMP/smie_module_test" modules || FAILED=1
}

function part_live {
  prepare_home
  for file in extensions/*/*.c test/extension/*.c; do
    gcc -std=c99 -Wall -Wextra -Isrc/api -D_GNU_SOURCE -fsyntax-only "$file" || fail "$file"
    g++ -x c++ -Wall -Wextra -Isrc/api -fsyntax-only "$file" || fail "$file as c++"
  done
  g++ -std=c++17 -O1 -g -Wall -Isrc test/smie_live_test.cpp -o "$TEMP/smie_live_test" -pthread -ldl || exit 1
  ( prepare_library; "$TEMP/smie_live_test" modules examples test/library ) || FAILED=1

  # a machine with gcc, but without math.h and the other files that belong to it: smie has its own. here the ordinary way is stopped

  mkdir "$TEMP/bin"
  echo '#!/bin/bash
for word in "$@"; do if [ "$word" = "-nostdlib" ]; then exec '"$(command -v gcc)"' "$@"; fi; done
echo "patch.c:3:10: fatal error: math.h: No such file or directory" >&2; exit 1' > "$TEMP/bin/gcc"
  chmod +x "$TEMP/bin/gcc"
  PATH="$TEMP/bin:$PATH" "$TEMP/smie_live_test" modules examples test/library || fail "playing without the headers of the system"
  g++ -std=c++17 -O1 -g -Wall -Isrc test/smie_document_test.cpp -o "$TEMP/smie_document_test" -pthread -ldl || exit 1
  HOME="$TEMP/home" "$TEMP/smie_document_test" "$TEMP" "$TOOLKIT" || FAILED=1
}

# exports one, and lets the validators try it. runs beside others, and says "done" when all is well

function export_one {
  FAILED=0
  build/smie-cli export "$(ls examples/{instruments,effects,other}/$1.graph 2>/dev/null)" --toolkit "$TOOLKIT" --out "$TEMP/$1" >/dev/null || return
  validate_vst3 "$TEMP/$1/"*.vst3
  [ -z "$VALIDATOR" ] || "$VALIDATOR" validate "$TEMP/$1/"*.clap > "$TEMP/said/$1.clap.txt" 2>&1 || { cat "$TEMP/said/$1.clap.txt"; return; }
  [ $FAILED = 1 ] || echo done
}

function part_export {
  prepare_hosts

  # they all have to build and pass the validators. a few at a time, each one writes what it says to a file of its own

  [ -n "$VALIDATOR" ] || echo "skipped: clap-validator was not found"
  JOBS=$(( $(nproc) - 1 )); [ $JOBS -ge 1 ] || JOBS=1; [ $JOBS -le 6 ] || JOBS=6
  NAMES="moves swarm chimes ensemble kinds pedals icicles smoke choir mael synth lead beat echo drone tabs paths talk mosaic blobs hello spiral blocks clang dream mirror tunnel flight orbit babble order draw life patchbay upside finger radio relief lava drawing stars window rain paint harp ghost pad space duck drums chords arp pattern tuned robot bells waves samples amp glitch octaves broken shadow hand dictator jump time scrub sweep multiband layers follow parts sync phases players reeds cymbal slow clouds walls places groove singer mouth skin banjo saxophone glass whistle epiano tubes show compressor gate limiter equalizer echoes shaper timeline surprise terrain"
  mkdir -p "$TEMP/said"
  for name in $NAMES; do
    while [ $(jobs -rp | wc -l) -ge $JOBS ]; do wait -n; done
    export_one "$name" > "$TEMP/said/$name.txt" 2>&1 &
  done
  wait
  for name in $NAMES; do
    grep -v "^done$" "$TEMP/said/$name.txt"
    grep -h "tests run" "$TEMP/said/$name.clap.txt" 2>/dev/null
    [ "$(tail -n 1 "$TEMP/said/$name.txt")" = done ] || fail "$name"
  done

  # what some of them sound like, and how they follow the host

  for name in drone echo synth lead beat mael; do
    "$TEMP/smie_host" "$TEMP/$name/"*.clap "$TEMP/$name.wav" || fail "$name"
    "$TEMP/smie_vst3_host" "$TEMP/$name/"*.vst3 sound "$TEMP/$name.wav" || fail "$name as vst3"
    [ "$name" != synth ] || "$TEMP/smie_host" "$TEMP/$name/"*.clap notes || fail "a knob for one note"
    [ "$name" != mael ] || "$TEMP/smie_host" "$TEMP/$name/"*.clap "$TEMP/$name.wav" | grep -q "latency: 96 of 48000" || fail "how late it is"
    [ "$name" != beat ] || "$TEMP/smie_host" "$TEMP/$name/"*.clap song || fail "following the tempo"
  done

  # how long they are heard after the sound has stopped, also as vst3. 2147483647 and 4294967295 are forever

  for item in "echo 2147483647 4294967295" "drone 2147483647 4294967295" "duck 0 0" "space 145440 145440"; do
    set -- $item
    "$TEMP/smie_host" "$TEMP/$1/"*.clap tail | grep -q "^tail $2, said" || fail "the tail of $1"
    "$TEMP/smie_vst3_host" "$TEMP/$1/"*.vst3 tail | grep -q "^tail $3$" || fail "the tail of $1 as vst3"
  done
  "$TEMP/smie_host" "$TEMP/space/"*.clap tail 4 | grep -q "^tail 145440, said 1, then 144144[01], said 1$" || fail "a tail that follows the knob"
  "$TEMP/smie_host" "$TEMP/duck/"*.clap side || fail "the sidechain"
  "$TEMP/smie_vst3_host" "$TEMP/duck/"*.vst3 side || fail "the sidechain as vst3"
  "$TEMP/smie_host" "$TEMP/amp/"*.clap tail | grep -q "^tail 79200, said" || fail "the tail of two sound files"
  [ "$("$TEMP/smie_host" "$TEMP/drums/"*.clap keys)" = "36 kick, 38 snare, 42 hat, " ] || fail "names on the keys"
  [ "$("$TEMP/smie_host" "$TEMP/chords/"*.clap keys)" = "" ] || fail "no names on the keys"
  "$TEMP/smie_host" "$TEMP/pad/"*.clap presets > "$TEMP/presets.txt" || { fail "presets"; cat "$TEMP/presets.txt"; }
  grep -q "^Warm pad, Dark clouds, Plucked glass, Brass, $" "$TEMP/presets.txt" && grep -q "Cutoff 350.0 Hz, .*Sweep up 0.080 s, .*Volume -10.000 dB, " "$TEMP/presets.txt" || { fail "what is in the presets"; cat "$TEMP/presets.txt"; }
  "$TEMP/smie_vst3_host" "$TEMP/pad/"*.vst3 presets > "$TEMP/presets.txt" || { fail "presets as vst3"; cat "$TEMP/presets.txt"; }
  grep -q "^My own, Warm pad, Dark clouds, Plucked glass, Brass, $" "$TEMP/presets.txt" || fail "the names of presets as vst3"
  "$TEMP/smie_host" "$TEMP/drums/"*.clap presets > /dev/null && fail "presets that aren't there"
  "$TEMP/smie_host" "$TEMP/drums/"*.clap outputs || fail "more outputs"
  "$TEMP/smie_vst3_host" "$TEMP/drums/"*.vst3 outputs || fail "more outputs as vst3"
  "$TEMP/smie_host" "$TEMP/arp/"*.clap texts > "$TEMP/texts.txt"
  grep -q "^Order: names up = 1, up-down = 3, random = 5,$" "$TEMP/texts.txt" || { fail "names for the values"; cat "$TEMP/texts.txt"; }
  "$TEMP/smie_host" "$TEMP/pedals/"*.clap texts | grep -q "^Order: names drive > phaser > echo > room = 0, drive > room > phaser > echo = 12, room > echo > phaser > drive = 23,$" || fail "the order as text"
  grep -q "^Octaves: steps 1 = 1, 3 = 3, 4 = 4,$" "$TEMP/texts.txt" && grep -q "^Hold: names off = 0, on = 1, on = 1,$" "$TEMP/texts.txt" || { fail "whole numbers in the host"; cat "$TEMP/texts.txt"; }
  "$TEMP/smie_host" "$TEMP/chords/"*.clap sends || fail "sending notes"
  "$TEMP/smie_vst3_host" "$TEMP/chords/"*.vst3 sends || fail "sending notes as vst3"

  # a library: it must be there when it is built, and everything that is opened is closed again

  build/smie-cli export test/library/library.graph --modules test/library --toolkit "$TOOLKIT" --out "$TEMP/library" 2>&1 | grep -q "^error: the library smietest isn't installed" || fail "a library that isn't there"
  (
    prepare_library
    build/smie-cli export test/library/library.graph --modules test/library --toolkit "$TOOLKIT" --out "$TEMP/library" | grep -q "it only works where this is installed: smietest" || exit 1
    "$TEMP/smie_host" "$TEMP/library/"*.clap tail || exit 1
    [ -s "$SMIETEST_LOG" ] && [ $(grep -c open "$SMIETEST_LOG") = $(grep -c close "$SMIETEST_LOG") ] || { cat "$SMIETEST_LOG"; exit 1; }
    validate_vst3 "$TEMP/library/"*.vst3
    [ -z "$VALIDATOR" ] || "$VALIDATOR" validate "$TEMP/library/"*.clap > "$TEMP/validator.txt" 2>&1 || { cat "$TEMP/validator.txt"; exit 1; }
    build/smie-cli export test/library/library.graph --modules test/library --target c --out "$TEMP/library_c" > /dev/null && gcc -std=c99 -Wall -Werror -c "$TEMP/library_c/smie_library.c" -o "$TEMP/library.o"
  ) || fail "a library"

  # libraries in unusual places. the plugin finds them again without any help

  (
    prepare_library
    ODD="build/smie-cli export test/library/odd.graph --modules test/library/odd --toolkit $TOOLKIT --out $TEMP/odd_export"
    mkdir -p "$TEMP/odd_config/smie"
    $ODD 2>&1 | grep -q "^error: the library smieplace isn't installed" || exit 1
    echo "[libraries]
folder = $TEMP/odd place" > "$TEMP/odd_config/smie/settings.cfg"
    XDG_CONFIG_HOME="$TEMP/odd_config" $ODD 2>&1 | grep -q "^error: pkg-config can't find the package smieodd" || exit 1
    echo "folder = $TEMP/odd" >> "$TEMP/odd_config/smie/settings.cfg"
    XDG_CONFIG_HOME="$TEMP/odd_config" $ODD | grep -q "it only works where this is installed: smie.*, smie" || exit 1
    "$TEMP/smie_host" "$TEMP/odd_export/"*.clap tail
  ) || fail "libraries in unusual places"

  # the licenses follow the plugin

  cmp -s licenses.txt "$TEMP/pad/licenses.txt" || fail "licenses.txt beside an exported plugin"

  # without the window

  GUI=0 bash "$TEMP/pad/build.sh" >/dev/null && ! ldd "$TEMP/pad/smie_pad.clap" | grep -q libX11 || fail "export without a window"
}

# smie itself, as plugins

function part_plugin {
  prepare_hosts
  prepare_home
  if [ -n "$VALIDATOR" ]; then
    "$VALIDATOR" validate build/smie.clap > "$TEMP/validator.txt" 2>&1 || { fail "clap-validator smie"; cat "$TEMP/validator.txt"; }
    grep "tests run" "$TEMP/validator.txt"
  fi

  validate_vst3 build/smie.vst3
  "$TEMP/smie_host" build/smie.clap notes audio.skei.smie.synth || fail "a knob for one note, in smie"
  "$TEMP/smie_host" build/smie.clap side audio.skei.smie examples/effects/duck.graph || fail "the sidechain, in smie"
  "$TEMP/smie_host" build/smie.clap keys audio.skei.smie.synth examples/instruments/drums.graph | grep -q "36 kick, 38 snare, 42 hat, " || fail "names on the keys, in smie"
  "$TEMP/smie_host" build/smie.clap outputs audio.skei.smie.synth examples/instruments/drums.graph || fail "more outputs, in smie"
  "$TEMP/smie_host" build/smie.clap sends audio.skei.smie.synth examples/other/chords.graph || fail "sending notes, in smie"
  "$TEMP/smie_host" build/smie.clap sends audio.skei.smie.notes examples/other/chords.graph || fail "smie as a note effect"
}

# the window, on a screen that isn't there: add a filter, move a wire to it, and type

function part_window {
  prepare_home
  prepare_screen

  (
    echo "input 0.5 show wait 1000"; sleep 2
    xdotool mousemove 60 97 click 1 type --delay 50 "filt"; xdotool key Return; sleep 0.5             # search, and add it
    xdotool mousemove 484 459 mousedown 1 mousemove 500 400 mousemove 520 286; sleep 0.2; xdotool mouseup 1; sleep 0.5
    xdotool mousemove 1071 149 click 1; sleep 0.5                                                     # cutoff is a knob
    xdotool mousemove 300 300 click 1 mousemove 985 119 click 1; sleep 0.3; xdotool key --delay 50 ctrl+a type --delay 50 "My plugin"; sleep 0.2
    xdotool key --delay 50 Left Left Left Left Left BackSpace P End Left Left minus Return; sleep 0.5  # arrow keys
    echo "param 0 0.5 wait 500 save $TEMP/window_state params 1 load $TEMP/window_state wait 200 peak hide show wait 500 quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/window.txt" || fail "smie_window_host"
  grep -aq "show filter1" "$TEMP/window_state" || fail "knobs on a new module"
  grep -aq "wire in.left filter1.in" "$TEMP/window_state" || fail "moving a wire with the mouse"
  grep -aq "filter1 cutoff = 0.5000" "$TEMP/window.txt" || fail "a knob in the host"
  grep -aq "load ok" "$TEMP/window.txt" || fail "loading the state"
  grep -aq '"My Plug-in"' "$TEMP/window_state" || fail "typing a name"
  (echo "show wait 500 params 2 quit"; sleep 2) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.player > "$TEMP/player.txt" || fail "the player"
  grep -aq "Time left" "$TEMP/player.txt" || fail "the player should start with the echo"
  (
    echo "show wait 800"; sleep 2
    xdotool mousemove 500 300; sleep 0.2
    xdotool mousemove 100 41 click 1; sleep 1             # next
    echo "save $TEMP/player_state"; sleep 0.5
    xdotool mousemove 40 41 click 1; sleep 1              # previous
    echo "save $TEMP/player_state2"; sleep 0.5
    echo "quit"
  ) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.player_synth > "$TEMP/player.txt" || fail "the player for instruments"
  grep -aq '^plugin name *"Smie Parts"' "$TEMP/player_state" || fail "the next patch"
  grep -aq '^plugin name *"Smie Pad"' "$TEMP/player_state2" || fail "the previous patch"

  # drag a module into the graph, and then far down, out of the panel: the graph scrolls. the groups are closed from the start. close the one it was in, and open the next one

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 60 125 click 1; sleep 0.3; xdotool mousemove 60 146 mousedown 1 mousemove 200 300 mousemove 600 420; sleep 0.2; xdotool mouseup 1; sleep 0.3   # audio_in
    xdotool mousemove 600 420 mousedown 1 mousemove 600 440 mousemove 600 850; sleep 1; xdotool mouseup 1; sleep 0.3
    xdotool mousemove 60 125 click 1; sleep 0.3; xdotool mousemove 60 146 click 1; sleep 0.3; xdotool mousemove 60 356 click 1; sleep 0.5   # midi, notes
    echo "save $TEMP/drag_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/drag.txt" || fail "smie_window_host"
  grep -aq "node audio_in1" "$TEMP/drag_state" || fail "dragging a module to the graph"
  grep -a "node audio_in1" "$TEMP/drag_state" | awk '{ exit !($5 > 1000) }' || { fail "scrolling while a module is dragged"; grep -a "node audio_in1" "$TEMP/drag_state"; }
  grep -aq "node notes1" "$TEMP/drag_state" || fail "closing a group in the browser"
  grep -q '^groups = "\?midi"\?$' "$TEMP/home/.local/state/smie/audio.skei.smie.cfg" || { fail "remembering which groups are open"; cat "$TEMP/home/.local/state/smie/audio.skei.smie.cfg"; }

  # drop modules from the search on a wire, on a module, and on a pin. see src/graph/smie_drop.h

  (
    find_module() { xdotool mousemove 60 97 click 1 key ctrl+a type --delay 50 "$1"; sleep 0.4; }
    drag_first() { xdotool mousemove 40 125 mousedown 1 mousemove 200 200 mousemove $(($1 - 10)) $2; sleep 0.2; xdotool mousemove $1 $2; sleep 0.2; xdotool mouseup 1; sleep 0.5; }
    echo "show wait 1000"; sleep 2
    find_module drive;  drag_first 484 330
    find_module gain;   drag_first 484 330
    find_module noise;  drag_first 515 460
    echo "save $TEMP/drop_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/drop.txt" || fail "smie_window_host"
  for wire in "in.left gain1.in" "gain1.out out.left" "noise1.out out.right"; do grep -aq "^wire $wire" "$TEMP/drop_state" || { fail "dropping modules: $wire"; grep -a "^wire" "$TEMP/drop_state"; }; done

  # loose pins: a wire that is let go with alt or ctrl, on to the next one, and on a wire that is there. one of them is taken away again

  (
    drag_wire() { xdotool mousemove $1 $2 mousedown 1; sleep 0.1; xdotool mousemove $((($1 + $3) / 2)) $((($2 + $4) / 2)); sleep 0.1; xdotool mousemove $3 $4; sleep 0.1; [ -z "$5" ] || xdotool keydown $5; sleep 0.1; xdotool mouseup 1; sleep 0.1; [ -z "$5" ] || xdotool keyup $5; sleep 0.3; }
    echo "show wait 1000"; sleep 2
    drag_wire 484 209 300 280 alt
    drag_wire 300 280 300 400 ctrl
    drag_wire 300 400 484 461
    xdotool keydown alt mousemove 515 330 mousedown 1 mousemove 560 320 mousemove 620 320 mouseup 1 keyup alt; sleep 0.3
    echo "save $TEMP/pins_state"; sleep 0.3
    xdotool mousemove 300 280 click --repeat 2 --delay 60 1; sleep 0.4
    echo "save $TEMP/pins_state2 quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/pins.txt" || fail "smie_window_host"
  for wire in "in.left pin1.in" "pin1.out pin2.in" "pin2.out out.left" "in.right pin3.in" "pin3.out out.right"; do grep -aq "^wire $wire" "$TEMP/pins_state" || { fail "loose pins: $wire"; grep -a "^wire" "$TEMP/pins_state"; }; done
  grep -aq "^node pin3 thru 182 153" "$TEMP/pins_state" || fail "moving a loose pin"
  grep -aq "^wire in.left pin2.in" "$TEMP/pins_state2" || fail "a wire that stays without its loose pin"

  # all the modules small. see src/graph/smie_closer.h

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 200 570 click 1 key ctrl+a; sleep 0.3; xdotool key l; sleep 0.5; xdotool mousemove 170 570; sleep 0.3
    echo "save $TEMP/small_state"; sleep 0.5
    xdotool key l; sleep 0.5; echo "save $TEMP/large_state"
    echo "wait 200 quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/small.txt" || fail "smie_window_host"
  [ "$(grep -ac "^show .* small" "$TEMP/small_state")" = 2 ] || fail "making modules small"
  grep -aq "^node out audio_out 40 300" "$TEMP/large_state" && ! grep -aq " small" "$TEMP/large_state" || { fail "making them large again"; grep -a "^node" "$TEMP/large_state"; }

  # close the graph with the middle button, and open it again from the menu. then drop a new wire on nothing, and choose the first

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 185 70 click 2; sleep 0.3; xdotool mousemove 95 12 click 1; sleep 0.3; xdotool mousemove 113 159 click 1; sleep 0.5
    xdotool mousemove 484 213 mousedown 1 mousemove 600 250 mousemove 700 300; sleep 0.2; xdotool mouseup 1; sleep 0.3
    xdotool mousemove 740 101 click 1; sleep 0.5
    echo "save $TEMP/drop_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/drop.txt" || fail "smie_window_host"
  grep -aq "wire in.left [a-z_]*1\.in" "$TEMP/drop_state" || { fail "dropping a wire on nothing"; grep -a "^node\|^wire" "$TEMP/drop_state"; }
}

# look for a sound file: type a part of the name of a folder, and choose with the arrow keys. then again, with the mouse

function part_files {
  prepare_home
  prepare_screen
  mkdir -p "$TEMP/home/samples/drums" && for i in 1 2 10; do cp sounds/kick.wav "$TEMP/home/samples/drums/kick $i.wav"; done
  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "samples"; sleep 0.3; xdotool key Return; sleep 1.5
    xdotool mousemove 402 232 click 1; sleep 0.3; xdotool mousemove 980 380 click 1; sleep 0.3; xdotool mousemove 1037 512 click 1; sleep 0.3
    xdotool type --delay 50 "samp"; xdotool key --delay 100 Return Down Down Return; echo "peak wait 100"; sleep 0.3
    echo "peak"; xdotool key --delay 100 Down Down Down; echo "wait 100 peak"; sleep 0.3; xdotool key Return; sleep 1
    echo "save $TEMP/files_state1"; sleep 0.3
    xdotool mousemove 980 380 click 1; sleep 0.3; xdotool mousemove 1037 512 click 1; sleep 0.3
    xdotool mousemove 450 265 click 1; sleep 0.8; xdotool click --repeat 2 --delay 80 1; sleep 1
    echo "save $TEMP/files_state2 quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/files.txt" || fail "smie_window_host"
  grep -aq "file bell sound \"$TEMP/home/samples/drums/kick 2.wav\"" "$TEMP/files_state1" || { fail "choosing a file with the keys"; grep -a "^file" "$TEMP/files_state1"; }
  grep -aq "file bell sound \"$TEMP/home/samples/drums/kick 10.wav\"" "$TEMP/files_state2" || { fail "choosing a file with the mouse"; grep -a "^file" "$TEMP/files_state2"; }
  tr '\n' ' ' < "$TEMP/files.txt" | grep -q "peak 0.000 .*peak 0.[1-9]" || { fail "listening to a file before it is chosen"; grep peak "$TEMP/files.txt"; }
  grep -q 'sounds = "~/samples/drums/"' "$TEMP/home/.local/state/smie/audio.skei.smie.cfg" || fail "remembering the folder"

  # the right button on the front: another sound, and a value for a knob. and drag to another wave

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "samples"; sleep 0.3; xdotool key Return; sleep 1.5
    xdotool mousemove 309 41 click 1; sleep 1
    xdotool mousemove 360 290 click 3; sleep 0.5; xdotool mousemove 405 375 click 1; sleep 0.5
    xdotool mousemove 510 440 click 3; sleep 0.5; xdotool mousemove 530 455 click 1; sleep 0.4
    xdotool key --delay 50 ctrl+a; xdotool type --delay 50 "3000 hz"; sleep 0.3; xdotool key Return; sleep 0.5
    xdotool mousemove 650 300 mousedown 1 mousemove 700 300 mousemove 740 300; sleep 0.3; xdotool mouseup 1; sleep 0.5
    echo "save $TEMP/files_state3 quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/files.txt" || fail "smie_window_host"
  grep -aq 'file bell sound "kick.wav"' "$TEMP/files_state3" || { fail "choosing a sound on the front"; grep -a "^file" "$TEMP/files_state3"; }
  grep -aq '^set soft.cutoff 3000$' "$TEMP/files_state3" || { fail "typing a value on the front"; grep -a "soft.cutoff" "$TEMP/files_state3"; }
  grep -aq '^set growl.position 0.[78]' "$TEMP/files_state3" || { fail "dragging in the picture of a wavetable"; grep -a "growl.position" "$TEMP/files_state3"; }

  # the right button on a picture that sound is made of: another picture

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "drawing"; sleep 0.3; xdotool key Return; sleep 1.5
    xdotool mousemove 450 250 click 3; sleep 0.6; xdotool mousemove 480 283 click 1; sleep 1
    echo "save $TEMP/files_state4 quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/files.txt" || fail "smie_window_host"
  grep -aq 'file tones image "coast.png"' "$TEMP/files_state4" || { fail "choosing a picture to make sound of"; grep -a "^file" "$TEMP/files_state4"; }
}

function part_panels {
  prepare_home
  prepare_screen

  # drag a panel out of the window, another one into its new window, and a module from there to the graph.
  # it is the same when the window has been closed. then close the new window

  LAYOUT="$TEMP/home/.local/state/smie/audio.skei.smie.cfg"
  rm -f "$LAYOUT"
  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 984 70 mousedown 1 mousemove 1000 200 mousemove 1150 760; sleep 0.2; xdotool mouseup 1; sleep 0.5
    xdotool search --name "Knobs - Smie" windowmove 300 100; sleep 0.5
    xdotool mousemove 37 70 mousedown 1 mousemove 200 90 mousemove 400 700; sleep 0.2; xdotool mouseup 1; sleep 1.5
    cp "$LAYOUT" "$TEMP/layout1.cfg"
    echo "hide wait 300 show wait 700"; sleep 1.5
    xdotool search --name "Knobs, Modules - Smie" getwindowname
    xdotool search --name "Knobs, Modules - Smie" windowmove 0 100; sleep 0.5
    xdotool mousemove 60 486 click 1; sleep 0.3; xdotool mousemove 60 507 mousedown 1 mousemove 200 500 mousemove 600 420; sleep 0.2; xdotool mouseup 1; sleep 0.3
    echo "save $TEMP/windows_state"; sleep 0.2
    echo "close $(xdotool search --name "Knobs, Modules - Smie")"; sleep 0.7
    cp "$LAYOUT" "$TEMP/layout2.cfg"
    echo "quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/windows.txt" || fail "windows for panels"
  tr '\n' ' ' < "$TEMP/layout1.cfg" | grep -q "\[windows\] 1 = 300 100 .*\[window.1\] root = split-v .* = tabs knobs .* = tabs modules" || { fail "dragging panels to other windows"; cat "$TEMP/layout1.cfg"; }
  grep -aq "node audio_in1" "$TEMP/windows_state" || fail "dragging a module from another window"
  grep -q "inspector knobs" "$TEMP/layout2.cfg" && ! grep -q "windows" "$TEMP/layout2.cfg" || { fail "closing a window with panels"; cat "$TEMP/layout2.cfg"; }
  rm -f "$LAYOUT"

  # under the list of modules: drag the line above it, and hide the picture

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 60 97 click 1 type --delay 50 "lorenz"; sleep 1.5
    xdotool mousemove 60 498 mousedown 1 mousemove 60 450 mousemove 60 398; sleep 0.2; xdotool mouseup 1; sleep 0.3
    cp "$LAYOUT" "$TEMP/about1.cfg"
    xdotool mousemove 11 408 click 1; sleep 0.3
    cp "$LAYOUT" "$TEMP/about2.cfg"
    echo "quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/about.txt" || fail "under the list of modules"
  grep -q "^about_picture = 300$" "$TEMP/about1.cfg" && ! grep -q "about_closed" "$TEMP/about1.cfg" || { fail "making it higher under the list"; cat "$TEMP/about1.cfg"; }
  grep -q "^about_closed = 1$" "$TEMP/about2.cfg" || { fail "hiding the picture under the list"; cat "$TEMP/about2.cfg"; }
  rm -f "$LAYOUT"

  # a click on the picture opens the manual there, each program in its own way. and under the list of files, a click on the front opens the graph

  mkdir -p "$TEMP/docs" "$TEMP/tools" "$TEMP/readers" && cp tools/open_manual.sh "$TEMP/tools/" && cp docs/smie-manual.pages "$TEMP/docs/" && echo "not a book" > "$TEMP/docs/smie-manual.pdf"
  echo 'cat "'"$TEMP"'/reader"' > "$TEMP/readers/xdg-mime"
  for name in xreader okular firefox xdg-open; do echo 'echo "'$name' $*" >> "'"$TEMP"'/read.txt"' > "$TEMP/readers/$name"; done
  sed -i '1i #!/bin/bash' "$TEMP"/readers/*; chmod +x "$TEMP"/readers/*
  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 60 97 click 1 type --delay 50 "lorenz"; sleep 1.5
    xdotool mousemove 50 560; sleep 0.3
    for name in xreader okularApplication_pdf firefox something; do echo $name.desktop > "$TEMP/reader"; xdotool click 1; sleep 0.5; done
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "epiano"; sleep 1.5
    xdotool mousemove 80 520; sleep 0.3; xdotool click 1; sleep 1
    echo "save $TEMP/front_state quit"
  ) | PATH="$TEMP/readers:$PATH" "$TEMP/smie_window_host" build/smie.clap > "$TEMP/manual.txt" || fail "opening the manual"
  PAGE=$(grep "^lorenz " docs/smie-manual.pages | cut -d' ' -f2)
  printf '%s\n' "xreader --named-dest=module-lorenz $TEMP/docs/smie-manual.pdf" "okular --page $PAGE $TEMP/docs/smie-manual.pdf" "firefox file://$TEMP/docs/smie-manual.pdf#page=$PAGE" "xdg-open $TEMP/docs/smie-manual.pdf" | cmp -s - "$TEMP/read.txt" || { fail "opening the manual at a module"; cat "$TEMP/read.txt"; }
  grep -aq "Electric Piano" "$TEMP/front_state" || { fail "a click on the front under the list of files"; grep -a "^plugin" "$TEMP/front_state"; }
  rm -f "$LAYOUT"

  # a graph from another folder, chosen with the keys. it is saved there too

  mkdir -p "$TEMP/home/projects/old" && sed "s/^plugin name .*/plugin name \"From here\"/" examples/effects/echo.graph > "$TEMP/home/projects/old/echo 1.graph"
  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 24 12 click 1; sleep 0.3; xdotool mousemove 48 87 click 1; sleep 0.4; xdotool type --delay 40 "~/proj"; xdotool key --delay 100 Return; xdotool type --delay 40 "old"; xdotool key --delay 100 Return Down Down; sleep 0.3
    xdotool key Return; sleep 1; xdotool key ctrl+s; sleep 0.5
    echo "save $TEMP/other_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/other.txt" || fail "smie_window_host"
  grep -aq '"From here"' "$TEMP/other_state" || { fail "opening a graph from another folder"; grep -a "^plugin" "$TEMP/other_state"; }
  [ ! -e "$TEMP/graphs/from_here.graph" ] || fail "a graph from another folder should be saved there"
  grep -q 'graphs = "~/projects/old/"' "$LAYOUT" || { fail "remembering the folder with graphs"; cat "$LAYOUT"; }
  rm -f "$LAYOUT"

  # save as: a new name, one that is regretted, and one that is already there. then move a module to a new folder, and delete it. the test
  # has no folder of its own for modules, so they are together with those that come with smie

  sed "s/^module mix/module mix_2/" modules/mix.mod > "$TEMP/modules/mix_2.mod"
  (
    echo "show wait 1000"; sleep 2
    for name in "First one" "Second one" "First one" "~/other/new/In a folder"; do
      xdotool mousemove 24 12 click 1; sleep 0.3; xdotool mousemove 48 131 click 1; sleep 0.3
      xdotool key --delay 50 ctrl+a; xdotool type --delay 40 "$name"; sleep 0.2
      [ "$name" = "Second one" ] && xdotool key Escape || xdotool key Return
      sleep 0.4
    done
    xdotool mousemove 60 97 click 1 type --delay 50 "mix_2"; sleep 0.3
    xdotool mousemove 60 125; sleep 0.2; xdotool click 3; sleep 0.3; xdotool mousemove 100 163; sleep 0.3; xdotool mousemove 220 165; sleep 0.3; xdotool click 1; sleep 0.3    # move to, new folder
    xdotool type --delay 40 "old/mixers"; xdotool key Return; sleep 1.5; cp -r "$TEMP/modules/old" "$TEMP/moved"
    xdotool mousemove 60 125; sleep 0.2; xdotool click 3; sleep 0.3; xdotool mousemove 100 186; sleep 0.3; xdotool mousemove 220 188; sleep 0.3; xdotool click 1; sleep 0.5    # delete
    echo "restarts"                                               # and open a graph that is a little late
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "mael"; sleep 0.3; xdotool key Return; sleep 1
    echo "restarts quit"
  ) | "$TEMP/smie_window_host" build/smie.clap > "$TEMP/save_as.txt" || fail "save as"
  grep -q "First one" "$TEMP/graphs/first_one.graph" || fail "save as should write a file"
  grep -q '"In a folder"' "$TEMP/home/other/new/in_a_folder.graph" && [ ! -e "$TEMP/graphs/in_a_folder.graph" ] || fail "save as in another folder"
  [ -e "$TEMP/graphs/second_one.graph" ] && fail "escape in save as should not write anything"
  [ -e "$TEMP/moved/mixers/mix_2.mod" ] || fail "moving a module to a new folder"
  [ ! -e "$TEMP/modules/old/mixers/mix_2.mod" ] && [ -e "$TEMP/home/.local/state/smie/deleted/mix_2.mod" ] || fail "deleting a module"
  [ "$(grep restarts "$TEMP/save_as.txt" | tr '\n' ' ')" = "restarts 0 restarts 1 " ] || { fail "the host should be told about the latency"; cat "$TEMP/save_as.txt"; }
}

function part_front {
  prepare_hosts
  prepare_home
  prepare_screen

  # the front: move a knob, and turn one in the finished plugins

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 308 41 click 1; sleep 0.5; xdotool mousemove 181 98 click 1; sleep 0.3
    xdotool mousemove 400 260 mousedown 1 mousemove 440 230 mousemove 480 200; sleep 0.2; xdotool mouseup 1; sleep 0.3; xdotool key Right; sleep 0.3
    xdotool mousemove 185 70 click 1; sleep 0.3                    # back to the graph, because the layout is remembered
    echo "save $TEMP/front_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.synth > "$TEMP/front.txt" || fail "smie_window_host"
  grep -aq "^front knob tune2.semitones 105 5 70 90" "$TEMP/front_state" || { fail "moving a knob on the front"; grep -a "^front" "$TEMP/front_state"; }

  # the mouse over the pictures in the front, and over everything else there

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "groove"; sleep 0.3; xdotool key Return; sleep 1.5
    xdotool mousemove 308 41 click 1; sleep 0.7
    for y in 160 200 240 280 320 360 400 440 480 520; do for x in 400 440 480 520 560 600; do xdotool mousemove $x $y; sleep 0.03; done; done
    xdotool mousemove 460 200 click 1; sleep 0.3; xdotool mousemove 185 70 click 1; sleep 0.3
    echo "save $TEMP/over_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.synth > "$TEMP/over.txt" || fail "the mouse over the pictures in the front"
  grep -aq "^values line note" "$TEMP/over_state" && ! grep -aq "^values line note 0 0 12 0 3 0 7 10 0 0 12 0 15 10 7 3" "$TEMP/over_state" || { fail "drawing in a picture in the front"; grep -a "^plugin name\|^values" "$TEMP/over_state"; }

  sed 's/^smie-graph .*/smie-graph 11/; s/^plugin voices/plugin theme warm\n&/; s/^front box "Filter".*/& light/; s/^front box "Saws".*/& track/' examples/instruments/pad.graph > "$TEMP/warm.graph"
  build/smie-cli export "$TEMP/warm.graph" --toolkit "$TOOLKIT" --out "$TEMP/pad" >/dev/null || fail "export pad"
  grep -q "MTheme.panel = SMIE_FrontTheme::hex(0x372a22);" "$TEMP/pad/plugin.cpp" || fail "the theme of an exported plugin"
  LIGHT="$(sed -n '/^\[front\]/,/^\[editor\]/s/^box *= *\([0-9a-f]*\).*/\1/p' themes/light.cfg)"
  grep -q "MBoxThemes\[1\].box = SMIE_FrontTheme::hex(0x$LIGHT);" "$TEMP/pad/plugin.cpp" || fail "the theme of a box in an exported plugin"
  ( echo "show wait 1000"; sleep 2; xdotool mousemove 60 240 mousedown 1 mousemove 60 220 mousemove 60 200 mouseup 1; sleep 0.5; echo "params 1 pixels $LIGHT pixels 43342a hide wait 200 show wait 300 quit" ) | "$TEMP/smie_window_host" "$TEMP/pad/smie_pad.clap" > "$TEMP/front.txt" || fail "the window of an exported plugin"
  grep -q "Detune = 0.4000" "$TEMP/front.txt" || { fail "turning a knob in an exported plugin"; cat "$TEMP/front.txt"; }
  [ "$(grep -c "^pixels .*: [1-9][0-9][0-9][0-9]" "$TEMP/front.txt")" = "2" ] || { fail "two themes in an exported plugin"; cat "$TEMP/front.txt"; }

  # a list on the front: open it, and choose the fourth. then the wheel, for the next one

  build/smie-cli export examples/effects/sweep.graph --toolkit "$TOOLKIT" --out "$TEMP/sweep" >/dev/null || fail "export sweep"
  ( echo "show wait 1000"; sleep 2; xdotool mousemove 70 237 click 1; sleep 0.5; echo "params 1"; xdotool mousemove 70 225 click 1; sleep 0.5; echo "params 1"; xdotool mousemove 70 238 click 5; sleep 0.5; echo "params 1 quit" ) | "$TEMP/smie_window_host" "$TEMP/sweep/smie_sweep.clap" > "$TEMP/front.txt" || fail "the window of sweep"
  [ "$(grep "Kind = " "$TEMP/front.txt" | sed 's/.*(\(.*\)).*/\1/' | tr '\n' ' ')" = "steep-low high steep-high " ] || { fail "a list in an exported plugin"; cat "$TEMP/front.txt"; }

  # tabs: turn a knob on the second page. then scroll to the last knob in the box beside it, and turn that

  build/smie-cli export examples/instruments/tabs.graph --toolkit "$TOOLKIT" --out "$TEMP/tabs" >/dev/null || fail "export tabs"
  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 123 57 click 1; sleep 0.3; xdotool mousemove 50 110 mousedown 1 mousemove 50 120 mousemove 50 140 mouseup 1; sleep 0.3
    xdotool mousemove 324 100 click --repeat 12 --delay 30 5; sleep 0.8; xdotool mousemove 363 192 mousedown 1 mousemove 363 170 mousemove 363 150 mouseup 1; sleep 0.5
    echo "params 31 quit"
  ) | "$TEMP/smie_window_host" "$TEMP/tabs/smie_tabs.clap" > "$TEMP/front.txt" || fail "the window of tabs"
  ! grep -q "Ring 1 = 0.9500" "$TEMP/front.txt" && ! grep -q "Delay 2 = 0.6000" "$TEMP/front.txt" && grep -q "Delay 1 = 0.8000" "$TEMP/front.txt" && grep -q "Shape 1 = 0.6000" "$TEMP/front.txt" || { fail "tabs and scrolling in an exported plugin"; cat "$TEMP/front.txt"; }

  # and in the front editor: the page Loudness, a knob from the other box onto it, one more page, and that before the last

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 103 70 click 1; sleep 0.5; xdotool mousemove 60 97 click 1 type --delay 50 "tabs"; sleep 0.3; xdotool key Return; sleep 1.5
    xdotool mousemove 308 41 click 1; sleep 0.5; xdotool mousemove 181 98 click 1; sleep 0.3
    xdotool mousemove 608 253 click 1; sleep 0.3; xdotool mousemove 762 475 mousedown 1 mousemove 700 480 mousemove 600 490; sleep 0.2; xdotool mouseup 1; sleep 0.3
    xdotool mousemove 246 253 click 1; sleep 0.3; xdotool mousemove 439 126 click 1; sleep 0.3; xdotool mousemove 547 126 click 1; sleep 0.3
    xdotool mousemove 185 70 click 1; sleep 0.3
    echo "save $TEMP/tabs_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.synth > "$TEMP/front.txt" || fail "tabs in the front editor"
  grep -aq '^front pages 1 "Waves" "Delays" "Tone" "Page 5" "Loudness"' "$TEMP/tabs_state" && grep -aq "^front knob level2.gain 2[0-9]0 160 70 78 in 1 5" "$TEMP/tabs_state" || { fail "tabs in the front editor"; grep -a "^front" "$TEMP/tabs_state"; }

  # pictures: a slider with a handle, a switch with two frames, and a button. the background has a color that nothing else has

  python3 -I -c '
import struct, sys, zlib
def png(name, w, h, color):
    rows = b"".join(b"\0" + b"".join(bytes(color(x, y)) for x in range(w)) for y in range(h))
    part = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    open(sys.argv[1] + "/" + name, "wb").write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows)) + part(b"IEND", b""))
png("back.png", 500, 300, lambda x, y: (18, 52, 86, 255))
png("frames.png", 32, 64, lambda x, y: (255, 0, 0, 255) if y < 32 else (0, 254, 0, 255))
png("handle.png", 40, 20, lambda x, y: (0, 1, 253, 255))
' "$TEMP/pictures" || fail "making pictures"
  echo 'smie-graph 16
plugin name "Pictures"
plugin id "audio.skei.test.pictures"
node a number 0 0
node b number 0 0
set a.value -20000
set b.value -20000
node in audio_in 0 0
node out audio_out 0 0
wire in.left out.left
knob a.value "Up"
knob b.value "Switch"
front size 300 200
front picture "back.png" 0 0 300 200
front knob a.value 20 20 40 160 slider
front knob b.value 100 20 60 60 switch
front knob_picture a.value "handle.png" 0 bare
front knob_picture b.value "frames.png" 0 bare' > "$TEMP/pictures.graph"
  build/smie-cli export "$TEMP/pictures.graph" --toolkit "$TOOLKIT" --out "$TEMP/pictures_out" >/dev/null || fail "export with pictures"
  rm "$TEMP"/pictures/{back,frames,handle}.png                     # they are inside the plugin
  ( echo "show wait 1000 pixels 123456 pixels ff0000 pixels 00fe00 pixels 0001fd"; sleep 2; xdotool mousemove 130 50 click 1; sleep 0.3; xdotool mousemove 40 170 mousedown 1 mousemove 40 140 mousemove 40 100 mouseup 1; sleep 0.5; echo "pixels ff0000 pixels 00fe00 params 2 hide wait 200 show wait 500 pixels 123456 quit" ) | "$TEMP/smie_window_host" "$TEMP/pictures_out/pictures.clap" > "$TEMP/pictures.txt" || fail "a window with pictures"
  tr '\n' ' ' < "$TEMP/pictures.txt" | grep -q "123456: [1-9][0-9]\{3,\} pixels ff0000: [1-9][0-9]\{3,\} pixels 00fe00: 0 pixels 0001fd: [1-9][0-9]\{2,\} .*ff0000: 0 pixels 00fe00: [1-9][0-9]\{3,\} .*Up = 0.0000 .*Switch = 20000.0000 .*123456: [1-9][0-9]\{3,\} " || { fail "pictures in the window"; cat "$TEMP/pictures.txt"; }
  build/smie-cli export "$TEMP/pictures.graph" --toolkit "$TOOLKIT" --out "$TEMP/pictures_out" 2>&1 | grep -q "back.png: can't read file" || fail "a picture that is gone"

  # the list of presets, and the one before
  ( echo "show wait 1000"; sleep 2; xdotool mousemove 580 27 click 1; sleep 0.5; xdotool mousemove 560 95 click 1; sleep 0.5; echo "params 1"; sleep 0.5; xdotool mousemove 490 27 click 1; sleep 0.5; echo "params 1 quit" ) | "$TEMP/smie_window_host" "$TEMP/pad/smie_pad.clap" > "$TEMP/presets.txt" || fail "presets in the window"
  tr '\n' ' ' < "$TEMP/presets.txt" | grep -q "Detune = 0.0800 .*changes 17 .*Detune = 0.3500 .*changes 34 " || { fail "choosing a preset in the window"; cat "$TEMP/presets.txt"; }

  # what the host says about the knobs, with colors that nothing else has. also without colors, and for knobs that don't exist

  SIGNS="mapping 0 K1 ff00ff automation 1 2 00ff01 mapping 2 ? - automation 2 3 - mapping 999 K9 ff00ff automation 999 2 -"
  UNSIGN="mapping 0 off - automation 1 0 -"
  ( echo "show wait 1000 pixels ff00ff $SIGNS wait 500 pixels ff00ff pixels 00ff01 $UNSIGN wait 500 pixels ff00ff pixels 00ff01 hide $SIGNS quit" ) | "$TEMP/smie_window_host" "$TEMP/pad/smie_pad.clap" > "$TEMP/signs.txt" || fail "what the host says about the knobs"
  tr '\n' ' ' < "$TEMP/signs.txt" | grep -q "ff00ff: 0 pixels ff00ff: [1-9][0-9]* pixels 00ff01: [1-9][0-9]* pixels ff00ff: 0 pixels 00ff01: 0 " || { fail "showing what the host says about the knobs"; cat "$TEMP/signs.txt"; }
  # the color of the track: the knobs in the box "Saws" have it, and it can change

  echo "show wait 1000 pixels 12ef34 track Bass 12ef34 wait 500 pixels 12ef34 track Lead 34ef12 wait 500 pixels 12ef34 pixels 34ef12 track Lead - wait 500 pixels 34ef12 quit" | "$TEMP/smie_window_host" "$TEMP/pad/smie_pad.clap" > "$TEMP/track.txt" || fail "the color of the track"
  tr '\n' ' ' < "$TEMP/track.txt" | grep -q "12ef34: 0 pixels 12ef34: [1-9][0-9]* pixels 12ef34: 0 pixels 34ef12: [1-9][0-9]* pixels 34ef12: 0 " || { fail "the color of the track in the window"; cat "$TEMP/track.txt"; }
  (
    echo "show wait 1000 $SIGNS"; sleep 2
    xdotool mousemove 985 70 click 1; sleep 0.5; echo "wait 200 pixels ff00ff pixels 00ff01 $UNSIGN wait 500 pixels ff00ff pixels 00ff01 wait 100"; sleep 1
    xdotool mousemove 915 70 click 1; sleep 0.5                    # back to the inspector
    echo "quit"
  ) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.synth > "$TEMP/signs.txt" || fail "smie_window_host"
  tr '\n' ' ' < "$TEMP/signs.txt" | grep -q "ff00ff: [1-9][0-9]* pixels 00ff01: [1-9][0-9]* pixels ff00ff: 0 pixels 00ff01: 0 " || { fail "showing what the host says in the panel with knobs"; cat "$TEMP/signs.txt"; }

  "$TEMP/smie_vst3_host" "$TEMP/pad/smie_pad.vst3" window 4000 > "$TEMP/front.txt" & VST3=$!
  sleep 2; xdotool mousemove 60 240 mousedown 1 mousemove 60 220 mousemove 60 200 mouseup 1
  wait $VST3 || { fail "the window of an exported vst3 plugin"; cat "$TEMP/front.txt"; }
  grep -q "parameter 0 = 0.4" "$TEMP/front.txt" || { fail "turning a knob in an exported vst3 plugin"; cat "$TEMP/front.txt"; }

  # draw in the pictures: a drag over six steps in the upper row, and one note. it is saved with the plugin, also after it is changed again

  build/smie-cli export examples/other/groove.graph --toolkit "$TOOLKIT" --out "$TEMP/groove" >/dev/null || fail "export groove"
  (
    echo "show wait 1000 save $TEMP/groove0"; sleep 2
    xdotool mousemove 41 217 mousedown 1 mousemove 90 217 mousemove 141 217; sleep 0.2; xdotool mouseup 1; sleep 0.3
    xdotool mousemove 61 75 click 1; sleep 0.3
    echo "dirty wait 100 save $TEMP/groove1 wait 100"; sleep 0.5
    xdotool mousemove 41 217 click 1; sleep 0.3
    echo "save $TEMP/groove2 load $TEMP/groove1 hide show wait 500 save $TEMP/groove3 quit"
  ) | "$TEMP/smie_window_host" "$TEMP/groove/smie_groove.clap" > "$TEMP/groove.txt" || fail "drawing in an exported plugin"
  grep -q "^dirty [1-9]" "$TEMP/groove.txt" || { fail "the host should know there is something to save"; cat "$TEMP/groove.txt"; }
  [ "$(cmp -l "$TEMP/groove0" "$TEMP/groove1" | wc -l)" = "14" ] || { fail "drawing in an exported plugin should change seven numbers"; cmp -l "$TEMP/groove0" "$TEMP/groove1"; }
  [ "$(cmp -l "$TEMP/groove1" "$TEMP/groove2" | wc -l)" = "2" ] && cmp "$TEMP/groove1" "$TEMP/groove3" || fail "what is drawn should be saved"

  # the right button: type a value, regret another one, and choose another sound. it is saved, also when the file is gone

  build/smie-cli export examples/instruments/samples.graph --toolkit "$TOOLKIT" --out "$TEMP/samples" >/dev/null || fail "export samples"
  mkdir -p "$TEMP/home/a" && cp sounds/kick.wav "$TEMP/home/a/other.wav"
  (
    echo "show wait 1000 save $TEMP/sound0"; sleep 2
    xdotool mousemove 190 160 click 3; sleep 0.4; xdotool type --delay 40 "440,5"; xdotool key Return; sleep 0.3
    xdotool mousemove 50 160 click 3; sleep 0.4; xdotool type --delay 40 "0.9"; xdotool key Escape; sleep 0.3
    echo "params 3 dirty"; sleep 0.2
    xdotool mousemove 100 75 click 3; sleep 0.4
    xdotool mousemove 100 70 click 1; sleep 0.4                    # the folder called a
    xdotool mousemove 100 70 click 1; sleep 0.6; xdotool mousemove 2 2 click 1; sleep 0.3
    echo "dirty wait 100 save $TEMP/sound1 note 60 1 wait 300 note 60 0 load $TEMP/sound0 wait 100 save $TEMP/sound2 load $TEMP/sound1 save $TEMP/sound3"; sleep 1
    rm "$TEMP/home/a/other.wav"
    echo "load $TEMP/sound0 load $TEMP/sound1 note 60 1 wait 300 save $TEMP/sound4 quit"
  ) | "$TEMP/smie_window_host" "$TEMP/samples/smie_samples.clap" > "$TEMP/sound.txt" || fail "the right button in an exported plugin"
  tr '\n' ' ' < "$TEMP/sound.txt" | grep -q "Growl = 0.4000 .*(440.5 Hz) .*dirty 0 dirty [1-9]" || { fail "typing a value in an exported plugin"; cat "$TEMP/sound.txt"; }
  grep -aq "/a/other.wav" "$TEMP/sound1" || { fail "choosing a sound in an exported plugin"; cat "$TEMP/sound.txt"; }
  cmp "$TEMP/sound0" "$TEMP/sound2" && cmp "$TEMP/sound1" "$TEMP/sound3" && cmp "$TEMP/sound1" "$TEMP/sound4" || fail "the sound that was chosen should be saved"

  # pictures from files, pixels and all the rest. the label of the record is orange, and a plugin with another picture has none of it

  build/smie-cli export examples/other/show.graph --toolkit "$TOOLKIT" --out "$TEMP/show" >/dev/null || fail "export show"
  { cat examples/other/show.graph; echo 'file vinyl file "panel_metal.jpg"'; } > "$TEMP/show2.graph"
  build/smie-cli export "$TEMP/show2.graph" --toolkit "$TOOLKIT" --out "$TEMP/show2" >/dev/null || fail "export show with another picture"
  for name in show show2; do
    (echo "show wait 2000 pixels ed8524 wait 200 hide show wait 700 pixels ed8524 quit") | "$TEMP/smie_window_host" "$TEMP/$name/smie_show.clap" > "$TEMP/$name.txt" || fail "the window with pictures"
  done
  grep -q "ed8524: [1-9][0-9][0-9]" "$TEMP/show.txt" && ! grep -q "ed8524: 0" "$TEMP/show.txt" || { fail "a picture in an exported plugin"; cat "$TEMP/show.txt"; }
  grep -q "ed8524: 0" "$TEMP/show2.txt" || { fail "another picture in an exported plugin"; cat "$TEMP/show2.txt"; }

  "$TEMP/smie_vst3_host" "$TEMP/groove/smie_groove.vst3" window 4000 > "$TEMP/groove.txt" & VST3=$!
  sleep 2; xdotool mousemove 41 217 click 1
  wait $VST3 || { fail "the window of an exported vst3 plugin with pictures"; cat "$TEMP/groove.txt"; }
  grep -q "dirty 1$" "$TEMP/groove.txt" || { fail "drawing in an exported vst3 plugin"; cat "$TEMP/groove.txt"; }
}

function part_play {
  prepare_hosts
  prepare_home
  prepare_screen

  # the same window in a vst3 host: a knob on a new module goes to the host

  "$TEMP/smie_vst3_host" build/smie.vst3 window 6000 > "$TEMP/vst3.txt" & VST3=$!
  sleep 3
  xdotool mousemove 60 97 click 1 type --delay 50 "filt"; xdotool key Return; sleep 0.5; xdotool mousemove 1071 149 click 1
  wait $VST3 || { fail "the window as vst3"; cat "$TEMP/vst3.txt"; }
  grep -q "parameter 0 = 0.5" "$TEMP/vst3.txt" || { fail "a knob in the vst3 host"; cat "$TEMP/vst3.txt"; }

  # smie as an instrument: play on the piano, with the mouse and the keyboard

  (
    echo "show wait 1000"; sleep 2
    xdotool mousemove 300 620 mousedown 1; sleep 0.3; echo "peak"; sleep 0.2; xdotool mouseup 1; sleep 2
    echo "peak wait 100 peak"; sleep 0.5; xdotool keydown q; sleep 0.5; echo "peak"; sleep 0.2; xdotool keyup q; sleep 0.2
    echo "note 60 1 wait 200 note 60 0"
    xdotool mousemove 200 300 click 1 key --delay 50 ctrl+a ctrl+g ctrl+Return; sleep 0.5                # everything in a container, and into it
    echo "save $TEMP/synth_state quit"
  ) | "$TEMP/smie_window_host" build/smie.clap audio.skei.smie.synth > "$TEMP/synth.txt" || fail "the synth"
  awk '/^peak/ { n++; if ((n == 3) ? ($2 > 0.02) : (n != 2) && ($2 < 0.02)) bad = 1 } END { exit (bad || (n != 4)) }' "$TEMP/synth.txt" || { fail "playing on the piano"; cat "$TEMP/synth.txt"; }

  grep -aq "node keys notes .* container1" "$TEMP/synth_state" || fail "making a container"
}

function part_programs {
  prepare_home
  prepare_screen

  # the standalone program. it saves what is open when it stops, and has it next time

  # never to the real speakers, or from a microphone or a keyboard that is there: pipewire has a libjack of its own, that doesn't care about the name of the server

  JACK_FOLDER=$(ldconfig -p | grep "libjack.so.0 .*x86-64" | grep -v pipewire | head -1 | sed 's/.*=> //; s|/[^/]*$||')
  if command -v jackd >/dev/null && [ -n "$JACK_FOLDER" ]; then
    export LD_LIBRARY_PATH="$JACK_FOLDER" JACK_NO_START_SERVER=1 JACK_DEFAULT_SERVER="smie_test_$$"
    jackd -r -d dummy -r 44100 -p 256 > "$TEMP/jackd.txt" 2>&1 &
    JACKD=$!
    sleep 1
  else echo "skipped: jackd is not installed"; fi
  SILENT=; [ -n "$JACKD" ] || SILENT=--no-connect
  build/smie $SILENT examples/other/drone.graph > "$TEMP/standalone.txt" 2>&1 &
  SMIE=$!
  sleep 2
  [ -n "$JACKD" ] && { jack_lsp -c 2>/dev/null | grep -q "Smie:out_left" || fail "the standalone program and jack"; jack_lsp | grep -q "Smie:midi_in" || fail "midi through jack"; jack_lsp | grep -q "Smie:out8_right" || fail "more outputs through jack"; jack_lsp | grep -q "Smie:midi_out" || fail "midi out through jack"; }
  if [ -n "$JACKD" ]; then                                # settings for the sound
    build/smie --ports | grep -q "Smie:side_left" || fail "listing the ports"
    build/smie --name Second --out smie:in --in third --midi-in none --tempo 77 --session "$TEMP/second.session" examples/other/drone.graph > /dev/null 2>&1 &
    SECOND=$!
    sleep 3
    build/smie --name Third --no-connect > /dev/null 2>&1 &
    THIRD=$!
    sleep 3
    jack_lsp -c > "$TEMP/ports.txt"
    grep -A1 "^Second:out_left" "$TEMP/ports.txt" | grep -q "Smie:in_left" || fail "choosing where the sound goes"
    grep -A1 "^Second:in_right" "$TEMP/ports.txt" | grep -q "Third:out_right" || fail "connecting to something that comes later"
    grep -A1 "^Third:out_left" "$TEMP/ports.txt" | grep -q "system:" && fail "no connections"
    kill -USR1 $SECOND; sleep 1
    grep -aq "Smie Drone" "$TEMP/second.session" || fail "saving when a session manager asks for it"
    kill $SECOND $THIRD; sleep 4
    kill -0 $SECOND 2>/dev/null && fail "stopping when a session manager asks for it"
  fi
  if [ -n "$JACKD" ]; then                                # knobs on a keyboard: the first knob, the next page, and the next patch
    g++ -std=c++17 -O1 -Wall test/smie_keyboard.cpp -o "$TEMP/keyboard" -ldl || fail "smie_keyboard"
    (sleep 8; seq 0 127 | xargs printf "bf 15 %x\n"; echo "wait 400"; echo "b0 34 7f"; echo "b0 34 0"; seq 0 127 | xargs printf "bf 16 %x\n"; sleep 4; echo "b0 6b 7f"; sleep 8) | "$TEMP/keyboard" "Launchkey Mini MK4 37" daw > "$TEMP/keyboard.txt" &
    KEYBOARD=$!
    sleep 1
    build/smie --config player_synth --name Player --session "$TEMP/player.session" > /dev/null 2>&1 &
    PLAYER=$!
    sleep 9
    jack_lsp -c > "$TEMP/ports.txt"
    grep -A1 "^Player:midi_in" "$TEMP/ports.txt" | grep -q "Launchkey" || fail "connecting a keyboard"
    kill -USR1 $PLAYER; sleep 1
    grep -a "^set\|^plugin" "$TEMP/player.session" > "$TEMP/player1.txt"
    grep -q '^set big.detune 1$' "$TEMP/player1.txt" || { fail "a knob on a keyboard"; cat "$TEMP/player1.txt"; }
    sleep 4
    kill -USR1 $PLAYER; sleep 1
    grep -aq '^plugin name *"Smie Parts"' "$TEMP/player.session" || fail "the next patch, from a button on a keyboard"
    [ "$(head -2 "$TEMP/keyboard.txt" | tr '\n' ,)" = "9f 0c 7f,b6 1d 0f," ] || { fail "asking a keyboard for its knobs"; cat "$TEMP/keyboard.txt"; }
    kill $PLAYER; wait $KEYBOARD
    grep -q "06 15 01 'Detune' f7" "$TEMP/keyboard.txt" && grep -q "06 15 02 '1.00' f7" "$TEMP/keyboard.txt" && grep -q "06 20 00 'Smie Parts' f7" "$TEMP/keyboard.txt" && grep -q "b3 34 7f" "$TEMP/keyboard.txt" && grep -q "b3 6b 7f" "$TEMP/keyboard.txt" || { fail "the screen and the lights on a keyboard"; cat "$TEMP/keyboard.txt"; }
    [ "$(tail -1 "$TEMP/keyboard.txt")" = "9f 0c 00" ] || { fail "leaving the keyboard as it was"; cat "$TEMP/keyboard.txt"; }
  fi
  sleep 10                                                # it saves every ten seconds
  kill -0 $SMIE || fail "the standalone program stopped"
  kill $SMIE $JACKD
  SILENT=--no-connect                                     # the server is gone, and no other one should be used
  wait $SMIE 2>/dev/null
  grep -aq "Smie Drone" "$TEMP/home/.local/state/smie/audio.skei.smie.session" || fail "the standalone program should save what is open"

  # write a new module, without a file to begin with. then the program is killed before a change is saved

  build/smie $SILENT > "$TEMP/standalone.txt" 2>&1 &
  SMIE=$!
  sleep 2
  K="xdotool key --delay 40"
  xdotool mousemove 300 300 click 1; $K ctrl+m; xdotool type --delay 40 "louder"
  $K ctrl+End Up End BackSpace; xdotool type --delay 40 " * 4.0f;"; $K ctrl+s; sleep 1
  grep -q "out = s.last \* 4.0f;" "$TEMP/modules/louder.mod" || fail "writing a module"
  $K Return; xdotool type --delay 40 "// more"; sleep 2
  if command -v xclip >/dev/null; then
    $K ctrl+a ctrl+c; sleep 0.2
    timeout 5 xclip -selection clipboard -o | grep -q "module louder" || fail "copying to another program"
  fi
  kill $SMIE; wait $SMIE 2>/dev/null
  grep -q "// more" "$TEMP"/home/.local/state/smie/unsaved/*louder.mod || fail "text that isn't saved should be kept"

  # other changes that were not saved can be thrown away, with the menu

  UNSAVED="$TEMP/home/.local/state/smie/unsaved"
  mkdir "$TEMP/keep" && mv "$UNSAVED"/*louder.mod "$TEMP/keep/"
  echo "module x" > "$UNSAVED/%2Fsome%2Fmodules%2Fknob.mod"
  build/smie $SILENT examples/other/drone.graph > "$TEMP/standalone.txt" 2>&1 &
  SMIE=$!
  sleep 2
  xdotool mousemove 203 12 click 1; sleep 0.3; xdotool mousemove 260 130; sleep 0.2; xdotool click 1; sleep 0.5
  kill $SMIE; wait $SMIE 2>/dev/null
  [ -z "$(ls "$UNSAVED")" ] && [ -f "$TEMP/home/.local/state/smie/forgotten/%2Fsome%2Fmodules%2Fknob.mod" ] || fail "forgetting changes that were not saved"
  mv "$TEMP/keep"/* "$UNSAVED/"

  # and with the text editor, which has another name and id, it comes back

  build/smie $SILENT --config text_editor "$TEMP/modules/louder.mod" > "$TEMP/standalone.txt" 2>&1 &
  SMIE=$!
  sleep 2
  xdotool mousemove 300 300 click 1; $K ctrl+s; sleep 1
  kill $SMIE; wait $SMIE 2>/dev/null
  grep -q "// more" "$TEMP/modules/louder.mod" || fail "the text editor"

  # three files. the first tab is dragged behind the second one, the x closes it, and the middle button the one after it.
  # and the bar at the bottom shows the end of a long line

  mkdir "$TEMP/tabs"
  for i in 1 2 3; do echo "file $i" > "$TEMP/tabs/number$i.txt"; done
  printf '%0200d\n' 0 > "$TEMP/tabs/number2.txt"
  build/smie $SILENT --config text_editor "$TEMP/tabs/number1.txt" > "$TEMP/standalone.txt" 2>&1 &
  SMIE=$!
  sleep 2
  xdotool mousemove 300 300 click 1; sleep 0.2                    # there is no window manager here, so a new window has no keys until it is clicked
  for y in 131 154; do $K ctrl+o; sleep 0.5; xdotool mousemove 85 $y click 1; sleep 0.5; done
  xdotool mousemove 40 71 mousedown 1 mousemove 60 71; sleep 0.1; xdotool mousemove 130 71; sleep 0.2; xdotool mouseup 1; sleep 0.3
  xdotool mousemove 60 71; sleep 0.2; xdotool click 1; sleep 0.3                                            # number2
  xdotool mousemove 200 672 mousedown 1 mousemove 400 672; sleep 0.1; xdotool mousemove 890 672; sleep 0.2; xdotool mouseup 1; sleep 0.3
  xdotool mousemove 860 95 click 1 type "x"; sleep 0.3; $K ctrl+s; sleep 0.3
  xdotool mousemove 150 71; sleep 0.3; xdotool mousemove 189 71; sleep 0.2; xdotool click 1; sleep 0.3      # number1 is gone, and number2 is still shown
  xdotool mousemove 150 71 click 2; sleep 0.3                                                             # number3
  xdotool mousemove 300 300 click 1 type "y"; sleep 0.3; $K ctrl+s; sleep 0.5
  kill $SMIE; wait $SMIE 2>/dev/null
  [ "$(cat "$TEMP/tabs/number1.txt" "$TEMP/tabs/number3.txt" | tr -d '\n')" = "file 1file 3" ] || fail "the tabs of the text editor"
  [ "$(head -c 150 "$TEMP/tabs/number2.txt" | tr -d 0)" = "" ] && grep -q "x" "$TEMP/tabs/number2.txt" && grep -q "y" "$TEMP/tabs/number2.txt" || fail "the scroll bar of the text editor"
}

function part_extension {
  prepare_home
  prepare_screen

  # an extension that isn't part of smie, in its own place. it writes what happened to a file

  mkdir -p "$TEMP/home/.config/smie/extensions/api_test" && cp test/extension/api_test.c "$TEMP/home/.config/smie/extensions/api_test/"
  printf '[app]\nname = Test\nid = test\nplugin = yes\nextensions = edit graph api_test hello not_there\nstart = examples/synth\nwidth = 600\nheight = 400\n[layout]\nroot = split-h test_panel:* hello:*\n' > "$TEMP/home/.config/smie/api.cfg"
  (
    echo "show wait 1000"; sleep 4
    xdotool mousemove 100 150 click 1 keydown shift click 3 keyup shift mousemove 120 200 click 5; sleep 0.5
    xdotool key --delay 50 a shift+b ctrl+shift+t; sleep 1; xdotool mousemove 450 200 click 1; sleep 0.3
    echo "hide wait 200 show wait 300 quit"
  ) | SMIE_API_TEST="$TEMP/api.txt" "$TEMP/smie_window_host" build/smie.clap test > "$TEMP/extension.txt" || fail "a plugin with extensions"
  grep -q "^done" "$TEMP/api.txt" && grep -q "^stopped" "$TEMP/api.txt" && ! grep "FAILED" "$TEMP/api.txt" || { fail "the interface for extensions"; cat "$TEMP/api.txt"; }
  rm "$TEMP/home/.config/smie/api.cfg"
}

#----------------------------------------------------------------------

[ "$(type -t "part_$1")" = function ] || { echo "there is no part $1. there are: $PARTS"; exit 1; }
part_$1
[ $FAILED = 0 ] && echo "ok"
exit $FAILED
