# Smie

*A modular synth for musicians, and a workshop for coders.*

Makes audio plugins from graphs. You connect small modules written in C, and get readable C code and a plugin, as CLAP or VST3.

Smie is itself a CLAP plugin: draw the graph inside your DAW, and hear it while you work. It is also a program of its own, with sound
through JACK or PipeWire, and there is a command-line tool.

![Smie, with an instrument in it](docs/pictures/smie.png)

What you export has a window of its own, and needs nothing from Smie. These are four of the examples:

![Four plugins made with Smie](docs/pictures/plugins.png)

**[The manual](docs/smie-manual.pdf)** is a book with everything: all the modules with pictures, things to build, and how it works inside.

New here? [docs/guide.md](docs/guide.md) is a short guide: a first sound, a first module and a first plugin.
[docs/module-list.md](docs/module-list.md) has all the modules, and what they do.
What it can't do, and why, is in [docs/caveats.md](docs/caveats.md), and how to build it in [BUILD.md](BUILD.md).
[CHANGES.md](CHANGES.md) says what is new.

## Install

Needs 64-bit Linux with X11 (or XWayland) and OpenGL, and `gcc`, because Smie compiles the graph while you work.
Get the zip from the [releases](https://github.com/skei/Smie/releases), unpack it where it can stay, for example in your home folder, and write this in that folder:

    bash install.sh

If you have the source code instead (the green button on GitHub gives you that), build it first, see [BUILD.md](BUILD.md).
`install.sh` makes links to the plugins in `~/.clap` and `~/.vst3`, and says if something is missing. Nothing else is changed. If you move the folder, do it again.
`bash install.sh remove` takes the links away.

Five plugins show up in the DAW:

- **Smie** is the whole program. It starts as a wire from in to out
- **Smie Synth** is the same program as an instrument. It starts with a synth you can play
- **Smie Notes** is a note effect, for the instrument after it
- **Smie Player** and **Smie Player Synth** are only for playing: a list of effects or instruments, and the front of the one you choose.
  *Previous* and *Next* go through the list, and so do Page Up and Page Down

The plugins are the same file, with different configs, see "Make it your own" below. To run Smie without a DAW:

    build/smie                          continues where you were
    build/smie examples/other/drone.graph     opens a graph
    build/smie --config smie_synth      starts with a synth, and a piano to play it with
    build/smie --config smie_notes      only notes, for the instrument after it
    build/smie --config player_synth    only for playing, with all the instruments in a list

The outputs are connected to the first sound card, and all MIDI keyboards are connected, also those that come later. The inputs are not
connected to anything, because a microphone could begin to howl. The menu *Sound* has other sound cards, inputs, MIDI, the tempo and play/stop.

The knobs on your MIDI keyboard turn 8 knobs at a time, and a small number beside a knob shows which ones. Smie knows some keyboards already, like
Launchkey, APC Key 25, MPK mini 3, MIDImix and nanoKONTROL2. For others: *Sound*, *Knobs on the keyboard*, *Learn the knobs*, and turn them one after the other.
Buttons on the keyboard can choose the next 8 knobs, and the next preset, or the next patch in the player, and play. In a DAW, the DAW does this.
A Launchkey (MK3 and MK4) only sends its knobs when a DAW asks for them, so Smie does that too, through its DAW port, and puts it back when you quit. If a DAW is using that port already, Smie leaves it alone.
The screen on a Launchkey MK4 then shows the plugin and the page, and the name and the value of a knob while you turn it. The arrows are lit when there are more knobs, or more patches, to go through. If you don't want that, take away the lines `screen` and `lights` in `configs/keyboards.cfg`.

If you have your own way of doing this, Smie can leave it alone:

    build/smie --no-connect                       you, or a session manager, connects it
    build/smie --out Scarlett --midi-in none      a part of the name is enough. build/smie --ports shows the names
    build/smie --name Bass --session bass.smie    its own name in JACK, and its own file for what is open
    build/smie --tempo 96 --transport own         or jack: play, stop and tempo from the others in JACK

The same can be written below `[sound]` in `settings.cfg`, see below. Smie saves when it gets `SIGUSR1`, and saves and stops when it gets `SIGTERM`.
It only uses JACK, or PipeWire, which can do the same. There is no ALSA without them.

With a new version, unpack it beside the old one, and run `bash install.sh` there. If your own modules and graphs are in another folder, as below, it finds them too.

Smie uses the modules, examples and sounds in its own folder. `SMIE_HOME` can say that they are somewhere else.

Your own modules and graphs are saved in the same folder, and exported plugins go to `~/.clap` and `~/.vst3`. To have them somewhere else, copy
`configs/settings.cfg` to `~/.config/smie/` and change it:

    [folders]
    modules    = ~/smie/modules
    units      = ~/smie/units          # beside your modules, if this isn't here
    containers = ~/smie/containers
    sounds     = ~/smie/sounds
    pictures   = ~/smie/pictures
    graphs     = ~/smie/graphs
    export     = ~/smie/export         # the source code of the plugins you export
    clap       = ~/plugins/clap        # and the plugins
    vst3       = ~/plugins/vst3

    [export]
    optimize   = -O3                   # for gcc, -O2 if this isn't here
    vendor     = Your name             # filled in when you make a new graph
    url        = https://yourname.com

    [libraries]
    folder     = ~/libs/something      # for modules that use libraries in unusual places

**Folders with modules.** You can make folders in a folder with modules, and folders in those, and move modules between them while Smie runs. A graph only knows the name of a module, so it doesn't matter where it is.
Each folder is a group of its own in the list of modules, and a folder in a folder is a group in that group. *Move to*, in the menu of the right button on a module of yours, moves it for you. `graphs/` works the same way, in the list of files. A link to a folder somewhere else works too. To turn a folder off, put a dot in front of its name. If two modules have the same name, Smie says so, and uses the one that isn't in a folder, or else the first.
`modules/own/` and `units/own/` in the Smie folder are left out of git and of the zip, so what you put there is only yours.

The modules that come with Smie are still there. If you change one of them, your version is saved in your folder, and used instead.
The file is read when Smie starts, or when the plugin is added in the DAW.

| in the graph | |
|---|---|
| add a module | click it in the list on the left, or drag it to where you want it. Right-clicking the background works too, and has them sorted by group |
| find a module | Ctrl+B, type a few letters, and press Enter. The arrow keys choose another one |
| connect | drag from pin to pin. Orange is sound, blue is values |
| make a loop | connect it as any other wire. A menu offers to put a short delay in it, because something in the loop has to wait |
| connect something new | drag from a pin, and drop it on nothing. You get a list of modules that fit. A knob gets the range of the value it is for |
| put a module in the middle of something | drag it from the list to a **wire**, and it goes in between. On a **pin**, it is connected to it. On another **module**, it takes its place, with the wires, values and knobs that fit. What will happen is lit up before you let go, and undo takes it back. A module that is in the graph already can be moved to a wire too, if it has no wires yet |
| move or remove a wire | drag it away from the input. Drop it on nothing to remove it |
| tidy the wires | let go of a wire with Alt or Ctrl held, and a loose pin holds it there. Drag from the pin to go on. Alt-click or double-click a wire to put a pin on it, and double-click the pin to take it away. The sound is the same |
| select several | drag a box on the background, or shift-click. Ctrl+A is all |
| cut, copy, paste, duplicate | Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+D. Also between two Smies. It is ordinary text, so it can be sent to others too |
| remove | Delete or Backspace. The menu on the right mouse button has it too |
| make modules small | L makes the selected modules as small as icons, and large again. What is below comes closer. Ctrl+A first for the whole graph. Rest the mouse on an icon, and it opens as long as the mouse is there |
| scroll | drag with the right or middle button |
| reach something far away | drag the wire, the modules or the box to the edge of the graph, or past it. It scrolls, faster further out. The wheel zooms while you drag too |
| zoom | the wheel. There are scroll bars when something is outside. F, or double-click the background, shows everything |

The lists of modules and files show what each thing is for, at the bottom. The search looks there too. For a module you also see how it looks in the graph, and its pins in the colors of their wires: point at one to see what it is for. Click on the picture to read about the module in the manual. For a graph you see the front, and a click opens it. Drag the line above to make room for more, or click the small arrow to only have the text. The modules are in groups that are closed at first, and each has a color. Click the name of a group to open or close it, or right-click for all of them. Smie remembers which ones are open. The colors are in `[groups]` in the files in `themes/`, and a group of your own can be there too.
Right-click to delete one of your own. It is moved to `~/.local/state/smie/deleted/`, so you can get it back.

The line at the bottom tells about what is under the mouse: what kind of pin it is, its range, its value now, and what the module is for.

The menus show the rest of the shortcuts. To change them, open *Shortcuts* from the View menu, click on an action, and press the keys. Click somewhere in Smie first, so the DAW doesn't take the keys.

- **Select a module** to change its values on the right. Shift is slower, and double-click gives the default value.
- **Numbers** can be dragged up and down, and with Shift slowly. Double-click to type one. Some only have whole numbers, or names like *up* and *down*. You can choose that for a knob too: right-click it in the panel *Knobs*, and *The values are*. *Size in this panel* is in the same menu.
- **A range for a knob:** if it is too sensitive, right-click it in the panel *Knobs*, choose *From and to*, and type for example `0 to 0.3`. The text field is where the name is.
- **knob** beside a value makes it a parameter: in the DAW at once, and in the exported plugin. There can be 32.
  In a DAW with remote controls, like Bitwig, they come as pages of 8, one for each box, or each tab, on [the front](#the-front-of-the-plugin). Small boxes share a page.
- **Click the background** to see the plugin itself: its name, who made it, id, version and description, and the knobs. The titles can be changed.
  The id must be different for every plugin, and stay the same when you make a new version, or the DAW can't find it in old projects.
- **Text fields** work as elsewhere: arrow keys, Home and End, shift to mark, Ctrl to jump words, Ctrl+C, X, V and A.
- **Panels:** drag a tab to another place, or to the left or right to change the order. The x on a tab closes it, and so does the middle button.
  Drop it at the very edge of the window to give it that whole side. The toolbar is the top edge, and the line at the bottom is the bottom edge.
  The View menu opens a closed panel again, where it was. Drop a tab outside the window, and it gets a window of its own, where you can put more panels.
  Close that window, and they go back. Smie remembers the windows. Drag the line between two panels to change the size. The View menu also makes
  everything larger or smaller, and *Reset layout* goes back to how it was.
- **New** asks if it is an effect, an instrument, a note effect, or nothing at all. Undo brings the old graph back. To begin with something else, put
  your own graphs in `templates/`. They are in the same list.
- **Open** shows the graphs in your folder, and the examples: instruments, effects and others. `setups` has a small graph for each module, the ones in [the manual](docs/smie-manual.pdf), and *Open its setup* on the right button on a module opens the right one. `recipes` are the things to build in the manual. Folders you make in `graphs/` are shown too. **Open from** (Ctrl+Shift+O) finds a graph in any folder, and remembers where that was.
- **Save** writes `graphs/<name>.graph`. A graph that was opened from another folder is saved there, in the same file. The DAW project has its own copy.
  **Save as** asks for a new name, gives it a new id too, and leaves the old one as it was. To put it in another folder, choose one in the list, or write it before the name: `~/projects/My synth`.
- **Export CLAP** builds the plugin, and puts it in `~/.clap`, or where `settings.cfg` says. The message at the bottom says when it is done.
  **Export VST3** does the same, and puts it in `~/.vst3`. If you use both, the DAW shows the plugin twice.

## Make a synth

`build/smie --config smie_synth`, or **Smie Synth** on an instrument track in the DAW. New (Ctrl+N) gives you a very simple synth to begin with.

- **notes** gives the pitch, the gate (1 while the key is down) and how hard the key was hit. Connect them to other modules.
- **control** is a wheel or a knob on the keyboard, and **key_up** tells how fast the key was let go.
- **last_note** is for effects: only one key, the last one, without `notes` and `voices`. `control` works in effects too.
- **note_out** plays a note on something else, and **control_out** moves a controller there. After `notes` it is one `note_out` for each note.
- **Everything after it runs once for each note.** In the graph, these modules look like a small stack of cards.
- **envelope** opens and closes the sound. A note goes on until its envelopes are finished. Without one, it stops when the key is up.
- **voices** adds all the notes together. Put delay and other effects after it, so there is only one of them. `audio_out` adds them together too.
- **Voices** is how many notes there can be at the same time, 1 to 64. Click the background to see it, on the right. When there are too many,
  the oldest one ends.
- **Plays** is a button just above it: *several notes*, *one note*, or *one note, legato*. With one note, the last key wins, and when you let it go
  the sound goes back to a key that is still down. With legato, the envelopes don't start again as long as a key is down.
- **glide** in the `notes` module is how long the pitch takes to move from the last note to the new one. With legato it only glides
  when the keys overlap. Turn it into a knob like any other value.
- **Keys** is a piano. Play it with the mouse, or click on it and use the letters: Z to M is one octave, and Q to P the next.
  In **Smie** it is a tab beside the messages.
- Pitch bend (2 semitones), pressure, the pedal and MIDI controller 74 (timbre) work, also when they are different for each note in the DAW.
- **Knobs can be different for each note.** In Bitwig, a modulator that runs for each voice can move a knob for only that note. This works for knobs
  on everything before `voices`, and for a `knob` module that is only connected to such modules. A knob after it, like the volume, has one value for all
  notes. In Smie itself it then follows the last note.

`examples/instruments/synth.graph` shows most of this, `examples/instruments/lead.graph` plays one note with legato and glide, and `examples/instruments/pad.graph` is a larger synth in stereo, with chorus and reverb.
`examples/effects/space.graph` is an effect with the same reverb. `examples/other/beat.graph` plays by itself, and follows the tempo of the song.
`examples/effects/duck.graph` turns the sound down when something else plays. The other sound comes in through `side_in`, and is chosen in the DAW, where the plugin's *Sidechain* input is. Connect it to `listen_left` on `compressor` or `gate`.
`examples/effects/compressor.graph`, `gate.graph` and `limiter.graph` are effects that you drag in: the sound scrolls by, the threshold is a line on top of it, and the rest are dots on a curve. Drag the sound itself to make it louder.
`equalizer.graph` has a dot for each part of the sound, on top of what you hear, and the wheel makes it wider or narrower. `echoes.graph` shows each echo where it comes in the bar: drag them. `shaper.graph` is distortion where you bend the curve.
`timeline.graph` messes up loops: draw blocks in ten lanes, and the loop is repeated, played backwards, stopped like a tape, crushed or sent to an echo inside of them.
There are eight patterns: click on a number, or drag it to another one to copy it. Automate *Pattern* in the DAW, or let *Chain* play some of them after each other.
*Random* fills all of the lanes with new blocks, and a drag on it says how much. The die beside a name does it for one lane. With *Keys*, each lane has a key, from 36 (C) and up.
Hold Shift to move slowly, and double-click to take one of them back. The pictures belong to the modules, so your own plugins get them too.
`examples/instruments/drums.graph` is three drums on the keys 36 (C), 38 (D) and 42 (F#), each with its own output. `extra_out` is output 2 to 8, choose with `number`.
In the DAW, Smie always has 8 outputs in stereo, and an exported plugin has as many as the graph uses. `key_range` lets only some keys through, and a DAW that can show names on the keys gets them from what the modules are called, like `kick_key` for *kick*.
`examples/effects/tuned.graph` is an effect that rings with the last key. Send notes to it from another track. `examples/other/chords.graph` makes no sound itself, but plays a chord on the
instrument after it for each key. A graph with `note_out` and no sound in or out becomes a note effect when you export it. In JACK, notes go out of `midi_out`.
`examples/other/arp.graph` plays the keys you hold one by one, in time with the song. Its `arp` module can also play a synth in the same graph.
In the DAW, **Smie Notes** is Smie as a note effect: put it before an instrument, on the same track. It has no sound, only notes.
Pitch bend, pressure and controllers go through it, if the graph doesn't use them itself. *Other midi* in the inspector stops them. In a graph with sound, use Smie or Smie Synth.
`examples/effects/robot.graph` is a voice effect: sing or speak into it, and send notes to it from another track. `freeze`, `denoise` and `pitch_shift` are made the same way, with frequencies, and are 0.05 s late. The DAW makes up for that.
`examples/effects/hand.graph` is played with the mouse: hold the pad and drag, and a filter and echoes follow your hand. Or let the dot walk along a path that you draw, in time with the song.
The pad, the range slider and the curves in it are modules (`xy_pad`, `range`, `bend`, `curve_points`), so they can move anything.
`examples/instruments/finger.graph` has a pad too, and it moves three `surface` modules: how far to the right and how far up go in, and how high the ground is there comes out. Pull the points up and down.
`examples/effects/radio.graph` is an old tube radio. The scale, the pointers, the knobs and the green eye are pictures, and you can choose others: `xy_pad`, `range` and `curve_points` can have your own, and `film_knob` and `film_meter` play film strips.

`examples/effects/dictator.graph` has six effects and one slider: draw where on the slider each of them is on, or click on Random, and play all of them with one hand.
`examples/effects/multiband.graph` is a compressor for each part of the sound: drag the lines between the parts, and up and down for how loud each can be. A double-click makes a new part, and there is mute and solo.
`layers.graph` has the same picture, with an effect for each part, and `band_levels` is only the volumes. `sweep.graph` has a filter with seven kinds in a list.
`examples/effects/jump.graph` remembers the last beats: hold the mouse on the picture, and that part is played again and again. In `time.graph` you draw where in the last beats the sound comes from: backwards, slower, or a tape that stops.
`examples/other/pattern.graph` is an arpeggio that you draw: time is to the right, and the keys you hold are upwards, with chords if you like. It makes no sound itself, so put it before an instrument.
In `examples/instruments/scrub.graph` you drag through a sound file, as if the mouse was the needle.

`examples/effects/shadow.graph` needs no keys: somebody sings together with you, an octave below, or another place you choose. Your own voice can get a smaller or a larger head, or become a whisper. Nothing in it is late. `voice_shape` and `voice_size` do that, and `show_value` is the number that shows your tone. Put it on any wire.
`examples/instruments/waves.graph` is a pad that moves through a wavetable.
`examples/instruments/terrain.graph` is a landscape that each note runs around in. How high the ground is, is the sound. Drag the loop to another place, and its edge to make it larger.
Pictures can be sound too, and the right button on them lets you choose a .png or .jpg of your own. In `examples/instruments/relief.graph` a picture is the landscape: what is light is high. `examples/instruments/drawing.graph` plays a picture from the left to the right:
high up is a high tone, light is loud, red is left and blue is right. In `examples/effects/window.graph` your sound goes through one, and only what is light lets it through. And two are made by code: `lava`, a landscape that never stands still, and `stars`, dots that turn in space.
Pictures can also go through wires, the pink ones, and change on the way. In `examples/instruments/dream.graph` soft colors come back again and again, larger and turned, and each note runs around in them. In `examples/effects/mirror.graph` your sound draws a picture, and the picture is a filter for the same sound.
Three of them are from the demos of the nineties, after Tor-Helge's own old code: in `examples/effects/tunnel.graph` your sound pushes you through a tunnel, and the walls are the filter. In `examples/instruments/flight.graph` you fly over a landscape, and the edge between the mountains and the sky is the sound. In `examples/instruments/blobs.graph` balls float around and melt together, and how near they are is the sound.
And one is from Tor-Helge's old scripts for Reaper: in `examples/instruments/orbit.graph` three shiny balls jump in time with the song, made of rays of light, and the picture is the landscape that each note runs around in. Four more are new, with ideas from the same scripts: `examples/instruments/spiral.graph` plays melodies made of fibonacci's numbers, `examples/instruments/hello.graph` says words that you write by clicking on their sounds, `examples/instruments/clang.graph` is drums and metal from two sines that shake each other, and `examples/effects/blocks.graph` cuts your sound and a chord into small squares, and mixes the pieces.
`examples/instruments/babble.graph` is somebody who talks all the time, in no language at all.

What you draw can go through wires too, the yellow ones: bars, curves and paths. In `examples/instruments/paths.graph` you draw two ways through a landscape, and the sound goes from the one to the other. In
`examples/instruments/talk.graph` a voice that isn't heard itself decides how loud the overtones are in every note, so chords say words.

Do you have scripts for Reaper (JSFX)? `tools/jsfx_to_mod.py` makes modules of them, or at least the beginning of one: see [docs/jsfx.md](docs/jsfx.md).

`examples/instruments/samples.graph` plays sound files: .wav, .flac or .aiff. Select a `sampler` or `wavetable_file`, and choose another file in the inspector. The menu has what is in `sounds/`, so put your own there, or choose *Another file* and look for it in your folders. There you can also type a part of a name, use the arrow keys, or paste where it is. You hear each file you point out, and *Listen* turns that off. An exported plugin has the sounds inside it.

`examples/effects/amp.graph` is a guitar amplifier, with a speaker and a hall. They are `convolution` modules, which play your sound in a place somebody has recorded. Recordings like that are often called impulse responses, and any sound file with one can be used.
`examples/effects/bells.graph` makes metal and mist of what comes in. The green wires carry a spectrum, all the frequencies in the sound, between `to_spectrum` and `from_spectrum`. With several modules between them it is still only 0.05 s late.
`rain`, `paint`, `harp`, `ghost` and `upside` in the same folder do more with it: octaves that play backwards and change places, echoes where each frequency has its own time, a filter that you paint, anything at all tuned to a chord, and tones and noise taken apart. The pictures in them are modules too: `spectrum_echo`, `spectrum_paint` and `spectrum_tune`.
`examples/instruments/icicles.graph` and `examples/instruments/smoke.graph` are made of partials: a tone as a list of up to 512 sines, in a wire. `partials` makes the list, `partials_sound` plays it, and what is between them can light them one by one, let them ring, blur them until they are breath, or move them. Take the modules in another order, and it is another sound. In `examples/effects/choir.graph` you sing into it, and the notes you play get your voice. See [modules.md](docs/modules.md#wires-with-partials-built).
`examples/instruments/draw.graph` is all drawn: the melody with `bars`, the sound with `overtones`, and `bent_envelope` for how each note begins and ends. `in_key` keeps the melody in the scale you click on. In `examples/other/life.graph` the squares live their own life and pluck strings, and in `examples/effects/patchbay.graph` a `matrix` decides what moves what.
In `examples/effects/order.graph` you drag three effects into another order, like the tabs in an editor: is the equalizer best before the compressor, or after it? `effect_order` does that for any effects you connect to it. `examples/effects/pedals.graph` is a pedal board where the order is a container's, see *In any order* under containers.
`examples/effects/glitch.graph` cuts up what comes in, in time with the song, and is made for drums. `stutter` does the cutting: hold the button *Now* to do it yourself, and try other numbers in *Pattern*.
`examples/effects/surprise.graph` does that too, and each piece gets a filter of its own, or gets rough. `chance_filter` chooses them, and its picture shows what comes in the next steps. `round_wave` is the last bar around a circle, with another color where the sound is cut up. Both can be used without `stutter`.
`examples/effects/octaves.graph` is nine octaves to drag in, and knobs that turn the hits in a sound up or down against the rest. `examples/effects/broken.graph` makes a sound fall apart like a bad file, one octave at a time. Both are made with wavelets, which are as quick as the high tones are, and as slow as the low ones. `examples/effects/mosaic.graph` lets the octaves take turns, after bars that you draw.
`examples/effects/follow.graph` listens to a drum loop: the kick plays low bells, the hihat high ones, and the echo finds out how fast it is. `hits` opens a gate for each drum, and `beat` finds the beat, also when the music isn't in time with the song.
`examples/instruments/players.graph` has a clarinet, a flute, a trumpet and a string with a bow, `examples/instruments/reeds.graph` is a clarinet from small parts that you can take apart, and `examples/instruments/cymbal.graph` is a cymbal with a bow. See [modules.md](docs/modules.md#instruments-that-are-blown-bowed-and-shaken-built).
`examples/instruments/skin.graph` is a drum where you click on the skin, and `examples/instruments/banjo.graph` has strings on one. `examples/instruments/glass.graph` has wine glasses, and `examples/instruments/epiano.graph` is an electric piano. `examples/instruments/singer.graph` is a choir, and `examples/instruments/mouth.graph` is a mouth where you drag the tongue and the lips while it sings. See [modules.md](docs/modules.md#a-voice-built). `examples/other/show.graph` is something to look at: needles, a record that turns, a landscape of the frequencies, and plasma, all drawn by modules. See [modules.md](docs/modules.md#modules-that-draw-built). `examples/other/groove.graph` has a step sequencer and a grid for drums to click in. See [modules.md](docs/modules.md#the-mouse-in-the-picture-built) for how to make your own. `examples/effects/walls.graph` is a room where the walls breathe and the sound walks from side to side, and `examples/effects/places.graph` is a hall that turns into a bell and back. See [modules.md](docs/modules.md#rooms-that-change-built).
`examples/instruments/slow.graph` makes a bell last for a minute. Choose your own file: speech, drums, a whole song. `examples/instruments/clouds.graph` is a large, soft pad. See [modules.md](docs/modules.md#sound-that-is-stretched-until-it-is-a-cloud-built).
`examples/instruments/parts.graph` has oscillators made of small parts, from the group *building blocks*: a `phasor`, and something that makes a wave from it. See [modules.md](docs/modules.md#oscillators-from-small-parts-built). `examples/instruments/sync.graph` uses them for hard sync, and `examples/instruments/phases.graph` bends, folds and cuts the phase.
`examples/instruments/mael.graph` is made after sa_mael in SA_Toolkit2: two waves and two tuned delays that disturb each other. An exported graph with `notes`, and without `audio_in`, is an instrument in the DAW.

## Knobs and meters in the graph

New modules show their knobs in the graph. Drag a knob up or down (with Shift: slowly), and double-click to get the default back. The number is shown while the mouse is there.

- **K** shows the knobs of the selected modules, then only the main ones if the module has many, then none. In graphs you made before this, they are hidden: press Ctrl+A and K, and move the modules apart.
- When something is connected to that input, you see what comes in, but you can't turn it. With several notes, it is the highest of them.
- **knob**, **slider**, **number**, **onoff** and **button** are modules with nothing else. Connect one to as many params as you want. The first two go from `low` to `high`,
  which you set on the right. **button** is 1 as long as you hold it.
- **meter** shows how loud something is, from -60 dB to 0. Put it anywhere on a signal wire. **envelope** shows where it is.
- A container shows the params nobody has connected on the outside. Inside it, click on `knob` beside a pin to get a slider, number, switch, button or list instead,
  and the arrows to change the order.
- **scale** and the other modules under *math* fit something to a param: connect the pressure to `scale`, set `to_low` and `to_high`, and connect it to `detune` in `saws`.

## The front of the plugin

The front is the window that people see when they use the plugin you have made. Click **Front** in the toolbar to look at it. It is what is shown in
an exported plugin too, both CLAP and VST3.

- **It makes itself** to begin with: all the knobs, with a frame around the ones that belong to the same container or module, and the pictures on top.
- **Edit** lets you change it. Drag things to move them, and drag the lower right corner to change the size. The front itself has such a corner too.
  Things follow a grid, but not while you hold Ctrl. When *Edit* is off, the knobs can be turned.
- **The right button** (when *Edit* is off) on a knob is for typing a value. On the picture of a sound, or a wavetable from a file, it is for choosing another file.
  In exported plugins too: there a click on a sound uses it at once, and the list stays until you click outside it, so you can try many. The project in the DAW remembers where the file is, not the sound itself. If the file is gone, the plugin uses the sound that is built in.
- **Select several** with shift-click, or by dragging a frame around them. The arrow keys move them, and Delete takes them away. The plugin still has
  the knobs you take away, and **+ Knob** puts them back.
- **+ Text** and **+ Box** make text and frames. Double-click to write something else. A box takes what is inside with it when you move it.
- **+ Tabs** makes a box with pages, for plugins with many knobs. What you drop on it is in it, on the page that is shown. Click a tab to see another page. Double-click it, or write in the line above, to give it a name. **+ Page**, **- Page**, **<** and **>** are for more pages, fewer, and another order.
- **Scroll** (when a box is selected) lets it have more in it than there is room for. Drag the bar at the right, or use the wheel. Pages with tabs do it by themselves. **Tabs** makes pages of a box you have already. `examples/instruments/tabs.graph` has both.
- To take something out of such a box, drag it out. When you remove the box, what is in it goes too, and *Undo* brings it back.
- **knob** (when one is selected) changes how it looks: knob, slider, number, switch, button or list. A list opens when it is clicked, and is for knobs with steps, like the kind of a filter.
- **Colors** (when a frame is selected) gives the frame and all that is in it other colors than the rest, from the files in `themes/`. In a theme a color can also be `track`, and then it is the color of the track in the DAW. The theme *track* has that on the knobs.
- **Automatic** forgets what you have changed.

**Pictures** can be used for the knobs, and for what is behind them. `examples/instruments/epiano.graph` and `examples/effects/amp.graph` have some:

- With *Edit* on, select one or more knobs, and choose a .png or .jpg file under **Picture**. The menu has what is in `pictures/`, and *Another file* looks in your folders. **Text** takes away the title and the value around it.
- A strip with many frames, above or beside each other, is what most programs that make knobs save. If the frames are square, Smie finds out how many there are. Otherwise write it in *frames*.
- With one frame, a knob is turned: draw it so that it points up. For a slider it is the handle, the part that moves.
- A switch and a button have two frames, off and on. With one, it is darker when it is off.
- **+ Picture** puts one behind everything. *Fill* makes it as large as the front, and then it follows when you change the size.
- When you save the file in another program, the front changes within a second. An exported plugin has the pictures inside it, and there is room for 16 MB.

Things that draw, from the group *look* in the list of modules, are shown in the graph, and on the front:

- **scope** shows the wave, and **spectrum** which frequencies there are. Put them on a signal wire.
- **chart** shows how a value moves, like an envelope or an lfo.
- **dial** (in *controls*) is a knob that draws itself. Copy it with *Make a variant*, and draw your own.

With several notes, they show the last one that was played, if you put them before `voices`. `examples/instruments/pad.graph` has a front with most of this.

## Presets

A preset is the knobs of the plugin, saved under a name. They are above the knobs in the panel *Knobs*: `<` and `>` go through them, and a click on the name opens a menu with all of them, and with
*Save as new*, *Save*, *Rename* and *Delete*. They are a part of the graph, so save it afterwards. A plugin you export has them inside, and the DAW shows them in its own list of presets.
The window of the plugin gets a box where they can be chosen. If you have changed the front yourself, put it there with *Front*, *Edit*, *+ Knob*. `examples/instruments/pad.graph` has four presets.

## Containers

A container is a box with modules in it, and with its own pins. Use it to keep a big graph easy to read, and to use the same thing in several graphs.

- **Make one:** select some modules (drag over them) and press Ctrl+G. It gets a pin for every wire that goes in or out. The sound doesn't change, not even for a moment.
- **Look inside:** double-click on it. Escape, or the names above the graph, goes back out. There can be containers in containers.
- **More pins:** inside, drag from an input to the box called *in*, or from an output to the box called *out*. Click the background to see the
  pins on the right, where they can be renamed and removed. The values of the pins are on the container, and can be knobs on the plugin.
- **One pin for several modules:** inside, drag from the pin on *in* to as many inputs as you want.
- **Take it apart:** Ctrl+Shift+G.
- **Oversampling:** select the container, and click on *Oversampling* in the inspector for 2x, 4x or 8x. Distortion of bright sounds gets much cleaner, and 4x is usually enough. It costs about that many times more for what is inside.
  `clean_drive` in the list of containers uses it.
- **On and off:** click on *On and off* in the inspector, and the container gets a switch. When it is off, what is inside uses almost nothing of the processor, and the sound stops, or goes past it.
- **Choose one of several:** select the modules you want to choose between, for example a wavetable and a string, and press Ctrl+Alt+G (*Choose between them*). They are put in a container with a list of their names.
  Only the one that is chosen runs, and the others use almost nothing of the processor. Click on `knob` for `choice`, and the plugin gets the list too.
  - To add one more, open the container and put a module in. It is connected by itself, and is last in the list. Or start with `choice` from the list of containers, which is empty.
  - Modules that are connected to each other count as one, and get a container of their own.
  - Inside, the inspector shows all of them. Click on a name to hear it, and use the arrows to change the order. A name in the list is the name of the module, so give it a new name there.
  - `examples/instruments/kinds.graph` has four kinds of oscillators and three kinds of filters.
- **Many of the same:** select an oscillator, or more of the sound, and press Ctrl+Alt+M (*Many of these*). Up to 16 of what is inside now run at the same time. Turn `copies` to hear from one to all of them, and choose the highest number under *Copies* in the inspector.
  - An oscillator gets a `copy_tune` in front of it, so they are a little out of tune. Other things get a `copy`, with numbers that are different in each: connect them to what should be different.
  - `copy_pan`, last in the container, puts them from left to right. `copy_tones` gives each of them its own overtone, for bells.
  - They don't get louder when there are more of them, and there is no click when one comes or goes. But each of them costs as much as the first.
  - `swarm` and `chimes` (instruments) and `ensemble` (effect) are made like this, and `unison` in the list of containers is a fat saw.
- **In any order:** select some effects that are after each other, and press Ctrl+Alt+O (*In any order*). They are put in a container with a block for each of them. Drag a block to another place, also while it plays, and that one comes earlier or later.
  - It sounds like before until you move something. Click on `knob` for `order`, and the blocks are on the front of the plugin too.
  - To add one more, open the container and put an effect in. It is connected by itself, and gets the last place. Or start with `order` from the list of containers, which is empty.
  - Modules that belong together, like a mix of clean and dirty, move as one.
  - `examples/effects/pedals.graph` has four effects.
- **Use it in other graphs:** give it a good name, and choose *Save for other graphs*. Then it is in the list of modules, under *containers*. `two_saws`, `stereo_ladder`, `clean_drive`, `expression`, `choice`, `order` and `unison` are there already.
  You get a copy each time. Changing one doesn't change the others.
- **Vibrato from the mod wheel:** put `expression` between `freq` on `notes`, and the modules that need the pitch. The instruments in the examples have it. It also gives you `wheel`, 0 to 1, for something else, like how open a filter is.
- **Each finger, with MPE:** keyboards like Push 3 have bend, pressure and slide for each finger. The bend is in `freq` from `notes` already. Put `left` and `right` on `expression` last in the voice, right before `voices`, and pressing harder is louder and brighter, and sliding is
  brighter or darker, from where the finger was at first. The instruments in the examples have that too. On other keyboards nothing changes. `press` and `slide` are how much. The module inside is `touch`, and it can be used alone.
  In a DAW like Bitwig the DAW sends it for each note. When Smie is a program of its own, it finds out that the keyboard has MPE when you play, or say `mpe = on` under `[sound]` in `settings.cfg`.

## Write modules

A module is a small text file with C code. Smie has an editor for them, in the tab beside the graph.

- **New module** (Ctrl+M) starts with a small one that works. Type its name, change the code, and save with Ctrl+S.
  Then it is in the list of modules, and a file in `modules/`.
- **Edit module** opens the selected one. So does Enter, a double-click on it, or the right button in the list.
  When you save, you hear the change at once.
- **Make a variant** makes a copy with another name.
- **Edit the units it uses** opens the C files a module shares with others, like `fft.h`. They are called units, and you can add your own, see [docs/modules.md](docs/modules.md).
- **Mistakes** mark the line, and say what is wrong. The old version keeps playing. Click a red message to go to the place.
- **The keyboard** belongs to what you clicked last. The orange line on the tab shows when it is the editor, and then Save, Undo and
  Copy are about the text. Click in the graph, and they are about the graph.
- **Find** is Ctrl+F, and F3 finds the next one. Tab and Shift+Tab move the marked lines. Close a text with Ctrl+W.
- **Text you haven't saved** is kept in `~/.local/state/smie/unsaved/`, and comes back when you open the file again, also after a crash. *Forget unsaved changes* in the menu *Text* throws away all of it, except in files that are open.
- **Other editors** work too. Smie notices when a file is changed.

The format is described in [docs/modules.md](docs/modules.md).

`build/smie --config text_editor file.txt` is only the editor, for any small text file. It is made from `configs/text_editor.cfg`.

## Make it your own

A config is a small text file which says what the program is called, which parts it has, where they are, and which shortcuts it uses.
Copy one of the files in `configs/` to `~/.config/smie/`, give it a new `name` and `id`, and change it:

    [app]
    name       = Drone Box
    id         = org.example.dronebox      # must be different from all others, and never change
    plugin     = yes                       # also show it as a plugin in the DAW
    extensions = files edit graph knobs
    start      = examples/other/drone

    [layout]
    root       = split-v graph:* knobs:140

    [keys]
    F2         = file.save

`build/smie --config dronebox` runs `dronebox.cfg`. The DAW finds new plugins when it scans, and most only scan files that are changed,
so run `bash install.sh` again after adding one. All the words are explained in [docs/architecture.md](docs/architecture.md).

## Write extensions

An extension adds panels and menus to Smie. It is a directory with one or more C or C++ files, and Smie compiles it by itself. Three are included:

- **hello** is the smallest one, made to be copied
- **xy** is a square that turns two knobs at the same time. Click a name to choose another knob. The right button plays a note
- **c_code** adds *Export C code* to the File menu, for using a graph in your own projects

`build/smie --config extensions` shows all of them. To make your own:

1. Copy `extensions/hello` to `~/.config/smie/extensions/mine` (or to `extensions/mine`), and change it. The names inside must be different from those in *hello*
2. Copy `configs/smie.cfg` to `~/.config/smie/`, and add `mine` to the line with `extensions`
3. Start `build/smie`. The panel is in the View menu. If there is a mistake in the code, *Messages* says where

All an extension can do is in one file, with comments: [src/api/smie_api.h](src/api/smie_api.h). It can look at the graph and change it, read the C code, turn
knobs, play notes, and use all actions that have a name. After a change, start Smie again.

An extension can do everything a program can do, so only use the ones you trust. They are only loaded when a config asks for them, never because of a graph or a DAW project.

Smie runs your C code inside the DAW. A module that writes outside its own memory, or never finishes, can take the DAW with it.
So it is safer to write new modules in `build/smie`, and use them in the DAW afterwards.

## If something doesn't work

`bash info.sh` prints the version of Smie, and what kind of Linux, compiler, graphics and sound there is on your machine. Paste it when you report a mistake.
There are no names of you or your folders in it.

## From the command line

    build/smie-cli export examples/other/drone.graph
    build/smie-cli export examples/effects/echo.graph

The plugins end up in `export/smie_drone/` and `export/smie_echo/`. To use them in a DAW:

    mkdir -p ~/.clap
    cp export/*/*.clap ~/.clap/
    mkdir -p ~/.vst3 && cp -r export/*/*.vst3 ~/.vst3/        # or as VST3

- **Smie Drone** goes on an instrument track. It plays all the time, and doesn't need notes. Turn the volume down first.
- **Smie Echo** goes on any track with sound.

Exporting needs a little more than gcc: `g++`, and the files for developers from X11 and OpenGL. `bash install.sh` says what they are called.

### If Bitwig can't load a plugin

If the error says "No plugin found in file with sub path", and names a plugin you have never made, Bitwig remembers something old.
It happened to us twice 2026-12-27, with ids from other plugins. People see the same with commercial plugins
([one example](https://forum.vital.audio/t/1-6-4-clap-fedora-44-issue-fixed/19414)), so it looks like a bug in Bitwig, and not something Smie does.
"Reindex this location" was not enough. This was:

1. Close Bitwig
2. Move `~/.BitwigStudio/index` and `~/.BitwigStudio/cache/clap-metadata-*` to somewhere else (then you can put them back)
3. Start Bitwig, and let it scan again

## Make your own

Copy one of the files in `examples/`, and change it in a text editor. `build/smie-cli modules` lists what you can
connect. A new module is one text file in `modules/`. Both formats are described in [docs/modules.md](docs/modules.md).

    build/smie-cli check my.graph                 finds mistakes, without building
    build/smie-cli export my.graph --target c     only the C code, for your own project

Everything in the export folder is written again each time. Copy it first if you want to edit it by hand.

MIT license. What others have made is in [licenses.txt](licenses.txt). That file is also written beside each plugin you
export: put it with the plugin when you give it away. The plugin itself can have any license you like.
