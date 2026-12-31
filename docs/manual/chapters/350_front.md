# Knobs, front and presets

![From a graph to something others can use](front_page)

## Knobs

{^knob!on the plugin}{^parameters}A *knob* is a value that the DAW can see. Click **knob** beside the value in the inspector. In the graph, the pin gets a ring around it.

- Smie in the DAW always has 32 of them, and the first ones follow your list. A plugin you export has exactly the ones you made.
- The list is in the inspector, when you click the background. The titles can be changed there. Never change the order after the plugin is used in a song: add new ones at the end.
- {^remote controls}In a DAW with remote controls, like Bitwig, they come as pages of 8, one for each box, or each tab, on the front. Small boxes share a page.

In the panel *Knobs*, the right button on a knob has more:

- {^knob!range}***From and to*** gives it a smaller range. If a knob is too sensitive, write for example `0 to 0.3`.
- {^knob!names for the values}***The values are*** gives it whole numbers, or names: `off/on`, or `up/down/random`. The DAW shows them too.
- ***Size in this panel***, for small screens and large fingers.

**Good knobs.** A synth with 60 knobs is easy to make, and hard to play. Let one knob do several things: put a `knob` module in the graph, and connect it through a `scale` to each place. Then *Brightness* can open the filter, add a little drive, and turn down the bass, all at the same time.

![One knob, several places](controls)

## Knobs and meters in the graph

{^meters}The modules in the group [[Controls]] have nothing else than a knob, a slider, a number, a switch or a button. Use them for what the graph is about, and connect each to as many params as you want. `meter`, `chart`, `history`, `scope`, `spectrum` and `show_value` show what goes on. They are in [[Look]].

## The front

{^front}The front is the window that people see when they use your plugin. Click **Front** in the toolbar. What you see is what is in the exported plugin too.

![The front of an example, while Edit is on](windows/front_edit.png)

- **It makes itself** to begin with: all the knobs, with a frame around the ones that belong to the same container or module, and the pictures on top. For many plugins that is enough.
- **Edit** lets you change it. Drag things to move them, and drag the lower right corner to change the size. The front itself has such a corner too. Things follow a grid, but not while you hold Ctrl.
- **Select several** with shift-click, or by dragging a frame around them. The arrow keys move them, and Delete takes them away. The plugin still has the knobs you take away, and **+ Knob** puts them back.
- **+ Text** and **+ Box** make text and frames. Double-click to write something else. A box takes what is inside with it when you move it.
- {^tabs}**+ Tabs** makes a box with pages, for plugins with many knobs. What you drop on it is in it, on the page that is shown. Click a tab to see another page. Double-click it, or write in the line above, to give it a name. **+ Page**, **- Page**, **<** and **>** are for more pages, fewer, and another order.
- **Scroll** (when a box is selected) lets it have more in it than there is room for. Drag the bar at the right, or use the wheel. Pages with tabs do it by themselves. **Tabs** makes pages of a box you have already. `examples/instruments/tabs.graph` has both.
- To take something out of such a box, drag it out. When you remove the box, what is in it goes too, and *Undo* brings it back.
- **knob** (when one is selected) changes how it looks: knob, slider, number, switch or button.
- **Colors** (when a frame is selected) gives the frame and all that is in it other colors than the rest.
- **+ Picture** puts in a background, a logo, or something else from `pictures/`. **Picture** (when a knob is selected) makes a knob of a file with all its positions in it, below each other.

Pictures that modules draw can be on the front as well, and dragged in, like the curve in `equalizer`. {^front!the mouse only changes knobs}There is one rule: on the front, the mouse only changes values that are *knobs*. The DAW must know about everything that changes, or it can't save it or undo it. So if a dot in a picture doesn't move, make its value a knob.

**The right button** on a knob, when *Edit* is off, is for typing a value. On a picture of a sound, it is for choosing another file.

**Pictures for knobs** can be made with programs like KnobMan or Blender, or with a small script: `pictures/make_pictures.py` made the ones that are there. The file has all the positions of the knob, from the lowest to the highest, below each other or beside each other.

## Presets

{^presets}A preset is the knobs of the plugin, saved under a name. They are above the knobs in the panel *Knobs*: `<` and `>` go through them, and a click on the name opens a menu with all of them, and with *Save as new*, *Save*, *Rename* and *Delete*.

What is good to know:

- **They are a part of the graph.** They are saved in the `.graph` file, so save the graph afterwards. There are no other files.
- **An exported plugin has them inside.** The window gets a box where they can be chosen, and the DAW shows them in its own list: with CLAP in the preset browser (*preset discovery*), and with VST3 as programs.
- **The DAW can save its own presets too**, of any plugin, Smie included. For Smie itself, that is a very good way to keep a whole patch in the browser of the DAW: the graph is in it.
- They don't have the *lists* that you draw, like the steps in `sequencer`. So another preset gives another sound, and the melody stays.
- If you have changed the front yourself, put the box there with *Front*, *Edit*, *+ Knob*.
- Exported plugins can't save new presets in their own window. The DAW does that.
