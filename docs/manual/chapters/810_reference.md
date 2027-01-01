@part Reference
@intro Lists, words and places to read more.

# Actions and shortcuts

{^shortcuts}{^actions}Everything Smie can do is an *action*, with a name like `edit.undo`. Menus, toolbars and shortcuts only use the names, so a config can put them wherever it wants. The names are for `toolbar` in `[app]` and for `[keys]`, see [[Config reference]].

You can change the shortcuts yourself in *View, Shortcuts*: click one, and press the new keys.

!actions

## With the mouse, in the graph

{^mouse!in the graph}

| | |
|---|---|
| Drag from a pin to a pin | a wire |
| Drag from a pin to an empty place | a list of modules that fit |
| Drag a wire away from an input | moves it, or takes it away if you drop it on nothing |
| Let go of a wire with Alt or Ctrl | pins it there, with a loose pin. See [[Loose pins]] |
| Alt-click or double-click a wire | puts a loose pin on it. Double-click the pin to take it away |
| Drag a module | moves it, and all that are selected |
| Drag on the background | selects. Shift-click selects one more |
| Drag with the right or middle button | moves the view |
| Wheel | larger and smaller |
| Double-click a module | opens its code. A container: goes into it |
| Double-click the background | shows the whole graph |
| Click with the right button | what you can do with what is there. On the background: all the modules, in groups |
| On a knob: drag, shift and drag, double-click | turns it, slower, and back to where it began |

## In the editor

{^editor!keys}

| | |
|---|---|
| Ctrl+S | saves, and is heard |
| Ctrl+Z, Ctrl+Shift+Z | undo and redo |
| Ctrl+F, F3, Shift+F3 | find, the next and the one before |
| Tab, Shift+Tab | moves the marked lines in and out |
| Ctrl+Left, Ctrl+Right | one word |
| Home, End, Ctrl+Home, Ctrl+End | the ends of the line, and of the text |
| Shift with any of them | marks |
| Ctrl+W | closes |

# Words

{^words}The words in this book, in Smie, and in other places where people talk about sound and plugins.

@nolinks

| word | what it means |
|---|---|
| **action** | something Smie can do, with a name. Menus, buttons and shortcuts run actions |
| **aliasing** | false tones, because something was too high for the sample rate |
| **automation** | the DAW turns a knob, along the song |
| **block** | a small piece of time. The DAW asks for one at a time, and Smie works with at most 64 samples |
| **CLAP** | a format for plugins, open and free. Smie is made for it |
| **config** | a file that says what Smie is: which panels, which menus, and which kind of plugin |
| **container** | several modules in one box, with its own pins. Can be opened, and saved |
| **CV** | what modular people call a signal that controls something. In Smie it is just a signal |
| **cutoff** | where a filter begins to work |
| **DAW** | Bitwig, REAPER, Ardour and so on. Where the song is |
| **dB** | how much louder or softer. +6 dB is twice, -6 dB is half |
| **DC** | a part of the signal that doesn't move. It isn't heard, but takes space |
| **dry and wet** | the sound as it was, and with the effect |
| **envelope** | how something changes while a note lives. the module `envelope` is the common one |
| **export** | make a plugin of the graph, that doesn't need Smie |
| **extension** | adds panels and actions to Smie |
| **feedback** | what comes out goes in again |
| **fft** | turns sound into frequencies |
| **front** | the window of the plugin you make |
| **gain** | how many times louder |
| **gate** | a signal that is 1 while something is on, and else 0 |
| **gcc** | the compiler, which turns C into something the machine runs |
| **graph** | what you draw: modules and wires. And the file it is saved in |
| **harmonic** | a tone that is a whole number of times higher than the one you hear as the note |
| **Hz** | times a second |
| **id** | the name a DAW knows a plugin by. Never change it |
| **inspector** | the panel with everything about what is selected |
| **latency** | how late the sound comes out. The DAW moves the other tracks to fit |
| **legato** | notes that overlap don't begin again |
| **lfo** | an oscillator that is too slow to be heard, and is used to move things |
| **MIDI** | how keyboards and programs talk about notes and knobs |
| **modulation** | something turns a knob for you, while you play |
| **module** | one box in the graph. A text file with C in it |
| **MPE** | each finger has its own bend, pressure and slide |
| **node** | a module that is in a graph. The word is in the graph files |
| **note effect** | takes notes and gives notes. No sound |
| **oversampling** | runs a part of the graph 2, 4 or 8 times as fast, against aliasing |
| **panel** | one of the parts of the window: Graph, Editor, Knobs, Messages |
| **param** | an input with a knob on it. Changes about a thousand times each second |
| **partial** | one sine in a sound. A tone has many. Also a kind of wire, with a list of them |
| **phase** | where in its round a wave is, from 0 to 1 |
| **picture** | something to look at. Also a kind of wire, with a picture that moves |
| **pin** | where a wire begins or ends |
| **plugin** | a sound program that lives in a DAW |
| **poly, mono** | several notes at once, or one |
| **preset** | places for all the knobs, with a name |
| **Q, resonance** | how much a filter lifts the sound where it cuts |
| **sample** | one number of the sound. Or a short recording. This book says *sound file* for the last one |
| **sample rate** | how many samples there are in a second. 48000 is common |
| **sidechain** | a second sound into an effect, that controls it |
| **signal** | a wire with one number for each sample. Sound, or anything else that moves |
| **.so** | a library on Linux: machine code that a program can load |
| **spectrum** | how much there is of each frequency. Also a kind of wire |
| **state** | what a module remembers. Also what a DAW saves for a plugin |
| **tail** | what is still heard after the sound has stopped |
| **theme** | a file with colors |
| **unit** | C code that several modules share |
| **unison** | many of the same voice, a little out of tune |
| **values** | many numbers in one wire: bars, a curve, a path |
| **velocity** | how hard a key was hit |
| **voice** | all the modules for one note |
| **VST3** | a format for plugins, from Steinberg. Nearly all DAWs have it |
| **wavelets** | the sound in pieces, quick ones for what is high and slow ones for what is low. Also a kind of wire |
| **wavetable** | many waves in a row, that you can move through |

@links

# References and more to read

{^references}{^books}

## Books that are worth the time

All of these are free to read.

- **The Theory and Technique of Electronic Music**, by Miller Puckette, who made Pure Data. From a sine to a phase vocoder, with patches. [msp.ucsd.edu/techniques.htm](https://msp.ucsd.edu/techniques.htm)
- **Physical Audio Signal Processing**, by Julius O. Smith. Strings, pipes, rooms and horns. Everything in the group *physical* is in there somewhere. [ccrma.stanford.edu/~jos/pasp](https://ccrma.stanford.edu/~jos/pasp/)
- **Introduction to Digital Filters** and **Spectral Audio Signal Processing**, by the same. [ccrma.stanford.edu/~jos](https://ccrma.stanford.edu/~jos/)
- **The Art of VA Filter Design**, by Vadim Zavalishin. How to make filters that behave like the old ones. The `filter` in Smie is of this kind.
- **Audio EQ Cookbook**, by Robert Bristow-Johnson. One page, and it is in every equalizer in the world. [w3.org/TR/audio-eq-cookbook](https://www.w3.org/TR/audio-eq-cookbook)
- **Sound on Sound: Synth Secrets**, by Gordon Reid. 63 articles about how real instruments and real synthesizers work, and how one can pretend to be the other. Perfect with an empty graph beside it. [soundonsound.com](https://www.soundonsound.com/series/synth-secrets-sound-sound)

## Places

- **musicdsp.org**: small pieces of code for sound, for more than twenty years.
- **The CLAP project**: [github.com/free-audio/clap](https://github.com/free-audio/clap). The headers are short and well written.
- **Airwindows**, by Chris Johnson: hundreds of small effects, with source code, and a thought behind each. [airwindows.com](https://www.airwindows.com/)
- **LinuxMusicians** ([linuxmusicians.com](https://linuxmusicians.com/)) and **KVR** ([kvraudio.com/forum](https://www.kvraudio.com/forum/)): where people talk about all of this.

## Where Smie gets its ideas from

{^inspiration}

- **Synth Edit** and **SynthMaker**: that you can draw a plugin, and give it away.
- **Reaktor**: that a synthesizer can be opened, all the way down. And that there is a whole world of people who do it.
- **Bitwig's Grid**: phase signals, how good things can look, and that it all just works.
- **Max and Pure Data**: that there is no wall between playing and programming.
- **Modular hardware**: that a wire has no opinion about what is in it.
- **VS Code, Blender and Emacs**: that a program can be a place that people move into and rebuild.
- **The Synthesis ToolKit (STK)**, by Perry Cook and Gary Scavone: physical models that are small enough to be understood. Many modules in *physical* follow their ideas.
- **Tiny C programs from the demoscene**: that little is enough.

## All the links in this book

!links

# Licenses

{^licenses!of Smie}Smie is free, in both senses, under the MIT license:

!file LICENSE

This is what else is in there, and what must follow the plugins you give away. The same text is in `licenses.txt`, and is put in each folder you export.

!file licenses.txt | 24

Each of them is there with all of its text.
