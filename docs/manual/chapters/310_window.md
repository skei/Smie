@part Playing
@intro Smie as a modular synth: the window, the graph, notes, knobs, the front, and how it behaves inside of a DAW. You don't need to know anything about programming for this part.

# The window

![Smie Synth, with one of the examples in it](windows/synth.png)

{^window}This is what the parts are called. All of them are *panels*, and can be moved, closed and put in windows of their own.

| panel | what it is for |
|---|---|
| **Modules**, to the left | everything you can put in the graph, in groups. Type in the field at the top to search. A click puts one in, or drag it to where you want it. Under the list is the one you pointed at last: how it looks, its pins, and what it is for. Drag the line above it to make it higher, and the small arrow hides all but the text. Click on the picture to open this book at that module |
| **Files**, a tab beside it | your own graphs, and the examples, in folders. A click on a folder opens or closes it, and a click on a graph opens that. Under the list is the front of the one you pointed at last. The right button has more, like *Move to* |
| **Graph**, in the middle | modules and wires |
| **Editor**, a tab beside it | the C code of modules, and other texts |
| **C code**, the next one | what the whole graph becomes. Only for looking at, and quite interesting |
| **Front** | the window that your plugin will have. The button *Front* in the toolbar opens it |
| **Inspector**, to the right | the values of what you have selected. When nothing is selected, it is about the plugin itself |
| **Knobs**, a tab beside it | the knobs that the DAW sees, and the presets |
| **Keys**, at the bottom | a piano, and the letters on your keyboard after you have clicked on it |
| **Messages**, at the bottom | what went well, and what didn't. A red one can be clicked: it goes to the place it is about |

{^status line}**The line at the very bottom** tells about whatever is under the mouse: what kind of pin it is, its range, its value right now, and what the module is for. When you wonder what something is, point at it.

**The toolbar** at the top has the most used actions, and the name and the color of the track, if the DAW tells them. Without a DAW it has play, stop and the tempo.

## Moving things around

{^panels}
- **Drag a tab** to another place, or to the left or right to change the order.
- **Drop it at the very edge** of the window to give it that whole side.
- **Drop it outside of the window**, and it gets a window of its own, where you can put more panels. Close that window, and they go back.
- **The x on a tab** closes it, and so does the middle button. The menu *View* opens it again, where it was.
- **The line between two panels** can be dragged.
- **Ctrl+Plus** and **Ctrl+Minus** make everything larger and smaller.
- *Colors* in the menu *View* has the themes, and *Reset layout* puts everything back as it was the first time.

Smie remembers it all, one time for each of the programs. So Smie Synth and Smie can look different.

## Which panel has the keyboard

{^keyboard!which panel has it}The panel you clicked last. The orange line on its tab shows it. When it is the editor, then Save, Undo and Copy are about the text. When it is the graph, they are about the graph. When it is the piano, the letters are notes.

In a DAW, click somewhere in Smie first, or the DAW takes the keys. Some DAWs keep a few for themselves whatever you do, often Space.

## The other faces of Smie

![Smie Player: a list, and the front of the one you choose](windows/player.png)

**Smie Player** and **Smie Player Synth** are for when the building is done. No graph and no editor, only the front, and a list to choose from. See [[Only for playing]].

![The colors are files in themes/. This is the theme light](windows/light.png)

If you want something in between, or something else, make it: [[Configs]].
