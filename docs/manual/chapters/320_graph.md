# Working in the graph

## The short list

{^graph!working in it}

| | |
|---|---|
| add a module | click it in the list, or drag it to where you want it. Right-clicking the background works too, and has them sorted by group |
| find a module | Ctrl+B, type a few letters, and press Enter. The arrow keys choose another one. The search looks in what they do, not only in the names: try *vibrato* |
| connect | drag from pin to pin. Orange is sound, blue is values, green is a spectrum |
| connect something new | drag from a pin, and drop it on nothing. You get a list of modules that fit. A knob made this way gets the range of the value it is for |
| make a loop | connect it as any other wire. A menu offers to put a short delay in it, because something in the loop has to wait |
| move or remove a wire | drag it away from the input. Drop it on nothing to remove it |
| select several | drag a box on the background, or shift-click. Ctrl+A is all |
| cut, copy, paste, duplicate | Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+D. Also between two Smies. It is ordinary text, so it can be sent to others too |
| remove | Delete or Backspace |
| scroll | drag with the right or middle button |
| reach something far away | drag to the edge of the graph, or past it. It scrolls, faster further out. The wheel zooms while you drag too |
| zoom | the wheel. F, or a double-click on the background, shows everything |
| knobs on the modules | K, and Shift+K for the pictures |
| see the code of a module | select it and press Enter, or double-click it |
| take back | Ctrl+Z, up to 200 steps, and Ctrl+Y or Ctrl+Shift+Z |

## Wires and pins

{^wires}{^pins}Inputs are on top, and outputs at the bottom, so sound falls through the graph.

**An input has one wire.** A new one takes the place of the old. To put two things into one input, use `add` or `mix`. **An output can have as many as you like.**

**When an input has no wire, it uses a value.** For a signal it is usually 0, and for a param it is what the knob says. You can type another in the inspector.

{^right follows left}**In stereo modules, *right* uses *left*** when nothing is connected to it. So one wire is enough for a mono sound, and `audio_out` plays it in both ears.

**The colors tell how often something changes:**

![A param has one value for each small piece of time, and a signal has one for each sample.](blocks)

- {^signal}**Signal** (orange, solid line): a new value for each sample, 48000 times a second. Sound, and everything that must be quick or exact.
- {^param}**Param** (blue, dashed): a new value for each block of at most 64 samples, about a thousand times a second. Everything with a knob. It costs next to nothing.
- {^spectrum!wires}**Spectrum** (green, thick): a list of all the frequencies. Only between modules that work with those, see [[Spectrum]].

**They can be mixed.** A param can go into a signal input without any trouble. A signal can go into a param too: then the param takes the last sample of the block before, which is about a thousandth of a second late, and it is kept inside of its range. That is fine for an lfo into a cutoff. For fast things, use a module that has a signal input for it, like *fm* or *mod*.

{^math on params}Math on params is param. When only params go into `multiply`, `scale` or another module from the group *math*, what comes out is a param as well, and the pin turns blue.

## Loops

{^loops}{^feedback}When a sound goes back to where it came from, something in the circle has to wait, because a sound can't be ready before it is calculated. In many modular programs the wait is a whole block, and it changes with the settings of the sound card. In Smie it is **one sample**, and always the same.

When you connect the last wire of a loop, a menu asks what should wait: `delay1` (one sample) or `delay` (a time you choose). Some modules can wait by themselves, and then there is no question: `pipe`, `tuned_delay`, `skin` and `cymbal`. A signal into a param is also a wait, so a loop through a knob needs nothing.

Turn the volume down before you make loops. If one grows without end, Smie stops it at 12 dB over the top, and if it breaks completely, it is silent for a moment and begins again. Your ears are safe. Your neighbours, maybe not.

## Values

{^values, changing them}
- **Knobs** are turned by dragging up and down. With **Shift** it is slower. A **double-click** gives the default back.
- **Numbers** can be dragged too, or double-click to type one. Some have only whole numbers, or names, like *up* and *down*.
- When a wire decides a value, the knob shows what comes in, and can't be turned. With several notes, it shows the highest one.
- **K** goes from all the knobs on the selected modules, to only the most important ones, to none.

## Files that modules use

{^sound files}{^pictures!in modules}`sampler`, `convolution`, `wavetable_file`, `picture` and some others play or show a file. Select one, and the inspector has a button for it. The menu shows what is in `sounds/` or `pictures/`, also in your own folder. *Another file* finds one anywhere: type a part of the name, use the arrow keys, or paste where it is. You hear each sound you point at, and *Listen* turns that off.

Sound files can be .wav, .flac or .aiff, and pictures .png or .jpg.

## New, open and save

{^file!new, open, save}
- **New** asks if it is an effect, an instrument, a note effect, or nothing at all. To begin with something else, put graphs of your own in `templates/`. They are in the same list.
- **Open** shows your graphs, and the examples. Folders you make in `graphs/` are shown too. **Open from** (Ctrl+Shift+O) finds a graph in any folder.
- **Save** writes `graphs/<name>.graph`. A graph that was opened from another folder is saved there, in the same file.
- **Save as** asks for a new name, gives it a new id too, and leaves the old one as it was. To put it somewhere else, choose a folder in the list, or write it before the name: `~/projects/My synth`.

The DAW project has its own copy of the graph. Saving the project is enough to keep your work, and *Save* is for using it in other places.

## Undo

Every change is one step, also when it was a long drag, and there is room for 200 of them. New and Open can be undone too, so nothing is lost if you click wrong. What you delete in the *lists*, files and modules, goes to `~/.local/state/smie/deleted/`.

## Large graphs

{^graph!large ones}A graph with a few hundred modules is fine for the machine. For your eyes, use containers: they are in the next chapter but two. And these help too:

- Give modules names that say what they do. Click on one, and change the name at the top of the inspector.
- A `show_value`, `scope` or `meter` on a wire shows what goes on there. They don't change the sound.
- To listen to one part, connect it to `audio_out` for a moment. Undo puts it back.
