#!/bin/bash
# pictures of whole windows of smie, for the chapters. needs Xvfb, jackd, xdotool and imagemagick: bash docs/manual/tools/window_pictures.sh [name ...]

HERE="$(cd "$(dirname "$0")/.." && pwd)"; HOME_DIR="$(cd "$HERE/../.." && pwd)"
mkdir -p "$HERE/pictures/windows"
export WORK=$(mktemp -d) XDG_CACHE_HOME=/tmp/smie_window_cache LIBGL_ALWAYS_SOFTWARE=1 JACK_NO_AUDIO_RESERVATION=1

# name, config, width, height, theme, a graph, and xdotool words when it is open. sizes are for the config, and everything is twice as large
shot() {
  local name=$1 config=$2 w=$3 h=$4 theme=$5 graph=$6; shift 6
  [ -n "$WANT" ] && [[ " $WANT " != *" $name "* ]] && return
  ( n=$((300 + RANDOM % 500)); export DISPLAY=:$n JACK_DEFAULT_SERVER=win$n XDG_CONFIG_HOME=$WORK/$name/c XDG_STATE_HOME=$WORK/$name/s SMIE_HOME=$HOME_DIR
    mkdir -p $XDG_CONFIG_HOME/smie
    sed -e "s/^width .*/width = $w/; s/^height .*/height = $h\nscale = 2/" "$HOME_DIR/configs/$config.cfg" > $XDG_CONFIG_HOME/smie/$config.cfg
    printf '[look]\ntheme = %s\n[sound]\nout = none\n' $theme > $XDG_CONFIG_HOME/smie/settings.cfg
    Xvfb $DISPLAY -screen 0 ${w}x${h}x24 -nolisten tcp 2> /dev/null & x=$!
    jackd -n $JACK_DEFAULT_SERVER -r -d dummy -r 48000 -p 512 > /dev/null 2>&1 & j=$!
    sleep 1.5
    "$HOME_DIR/build/smie" --config $config "$HOME_DIR/$graph" > $WORK/$name.log 2>&1 & s=$!
    sleep 5
    id=$(xdotool search --name Smie 2>/dev/null | tail -1); xdotool windowmove $id 0 0
    sleep 1
    while [ $# -gt 0 ]; do case $1 in sleep) sleep $2; shift 2;; snap) import -window root "$HERE/pictures/windows/$2.png"; shift 2;; *) xdotool $1; shift;; esac; done
    xdotool mousemove 5 $((h - 3)); sleep 1.2
    import -window root "$HERE/pictures/windows/$name.png"
    kill $s; sleep 0.5; kill $j $x ) 2> /dev/null &
}
WANT="$*"
shot synth       smie_synth   2200 1500 dark  examples/instruments/pad.graph   "mousemove 900 700"
shot light       smie_synth   2200 1500 light examples/instruments/phases.graph
shot player      player       1920 1120 dark  examples/effects/equalizer.graph
wait
shot player_synth player_synth 1920 1280 dark  examples/instruments/terrain.graph
shot front_edit  smie_synth   2200 1500 dark  examples/instruments/pad.graph    "mousemove 616 82" "click 1" sleep 2 "mousemove 364 196" "click 1" sleep 1 "mousemove 905 690" "click 1" sleep 1
shot editor      smie_synth   2200 1500 dark  examples/instruments/synth.graph  "mousemove 930 694" "click --repeat 2 --delay 80 1" sleep 2
wait
shot extensions  extensions   2200 1500 dark  examples/instruments/synth.graph
shot timeline    player       1920 1120 dark  examples/effects/timeline.graph
wait
rm -rf "$WORK"
