# What's new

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
