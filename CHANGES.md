# What's new

## Not released yet

Graphs, presets and songs made with 0.1.1 work as before. Graphs that use the new containers or loose pins can't be opened in 0.1.1.

**Smie itself**

- A container that chooses: several oscillators, filters or anything else in it, one list with their names, and only the one that is chosen uses the CPU. Select the modules and press Ctrl+Alt+G. Example *kinds*
- A container with many of what is inside: up to 16 copies, each a little different. For a fat sound, strings that sound like a section, and bells made of many tones. Select the modules and press Ctrl+Alt+M. A knob says how many of them play. Examples *swarm*, *chimes* and *ensemble*, and the container *unison*
- Four modules that make the copies different: *copy*, *copy_tune*, *copy_tones* and *copy_pan*. Oscillators, lfos and noise are different by themselves
- Loose pins, to hold the wires in place and tidy the graph. Hold Alt or Ctrl when you let go of a wire, and it is pinned there. Or Alt-click a wire. They are gone before the sound is made
- A modulation matrix: connect up to eight things that move to `mod_matrix`, and eight knobs they should move, and drag in the squares for how much. The knobs stay where you put them, and are moved from there. They can still be turned, and be on the plugin. Example *moves*
- A container with effects in any order: it has a block for each of them, and you drag a block to another place while it plays. Select the effects and press Ctrl+Alt+O. Put the blocks on the front too, or let an lfo or the DAW change the order. Example *pedals*
- Under the list of modules you see the module itself, as it looks in the graph, with its pins in the colors of their wires. Point at a pin to see what it is for. The line above it can be dragged, and the small arrow hides all but the text
- Click on that picture to read about the module in the manual. It opens on the right page
- Under the list of files you see the front of the plugin. Click on it to open the graph

**Fixed**

- Smie could stop answering when two wide modules were shown in a small container on the front or in the graph
- A container with an on/off switch, inside the voices, could play a little of its old sound when it was turned on again

## 0.1.1

73 new modules and 35 new instruments and effects since 0.1.0. Graphs, presets and songs made with 0.1.0 work as before.

**Fixed**

- *Clouds* and *Slow* could make the CPU jump: all the voices did their heavy work at the same moment. The work is now in small pieces, evenly over the time, and the sound is the same. If you use the exported plugins, take the new ones

**Smie itself**

- Tabs and scrolling areas on the front of a plugin. Each tab is a page of knobs in the DAW too. Example *tabs*
- The lists of modules and files are trees, with folders in folders. Your own can be moved with the right mouse button, *Move to*
- `modules/` can have folders in it, and `modules/own/` is for what you want to keep to yourself
- Units, the C code that modules share, are in `units/`. One beside a module still works
- A small graph for each module in `examples/setups`, to see how it is used, and 15 things to build in `examples/recipes`
- Things to draw on: squares, bars, piano keys, envelopes, a matrix, knobs and meters from a strip of pictures

**New wires**

- **Pictures**: moving pictures that are made, mixed, blurred and echoed in the graph, and played as sound. Examples *dream*, *mirror*, *tunnel*, *flight*, *blobs*
- **Values**: a table of numbers, for bars, paths, patterns and landscapes. Examples *paths*, *talk*
- **Wavelets**: change a sound while it is in pieces. Example *mosaic*
- **Partials**: a sound as a list of up to 512 sines. Examples *icicles*, *smoke*, *choir*
- One line in a unit makes a new type of wire of your own. See [docs/modules.md](docs/modules.md), "Wires of your own"

**New sounds**

- The spectrum: draw it, pick pieces of it, tune it, slow it down, make a robot or a whisper of it. Examples *paint*, *harp*, *ghost*, *radio*, *rain*, *upside*, *window*
- Landscapes from pictures and from plasma, played by a point that runs around in them. Examples *relief*, *lava*
- Words made of sounds you click on, a string of numbers as a melody, and more: *hello*, *babble*, *spiral*, *orbit*, *clang*, *stars*, *blocks*
- Effects in an order you drag, and a patchbay: *order*, *patchbay*

**For coders**

- `tools/jsfx_to_mod.py` turns scripts for Reaper (JSFX) into modules. See [docs/jsfx.md](docs/jsfx.md)
- A module can see what is connected to it, and a unit can say which others it needs

If you build Smie yourself: do it again after the update, with `bash build/compile install`, because the units have moved.

## 0.1.0

The first public version.
