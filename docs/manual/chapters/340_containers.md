# Containers

{^containers}A container is a box with a graph in it, and with pins of its own. In Reaktor it would be a macro, in Pure Data a subpatch. Use it to keep a large graph easy to read, and to use the same thing in several graphs.

- **Make one:** select some modules (drag a box over them) and press **Ctrl+G**. It gets a pin for each wire that goes in or out. The sound doesn't change, not even for a moment.
- **Look inside:** double-click on it. **Escape**, or the names above the graph, goes back out. There can be containers in containers.
- **More pins:** inside, drag from an input to the box called *in*, or from an output to the box called *out*. Click the background to see the pins in the inspector, where they can be renamed, sorted and removed. The values of the pins are on the container, and can be knobs on the plugin.
- **One pin for several modules:** inside, drag from the pin on *in* to as many inputs as you want. One knob then turns all of them.
- **Other faces:** click on `knob` beside a pin to get a slider, a number, a switch or a button instead.
- **Take it apart:** **Ctrl+Shift+G**.

A container costs nothing. It is only there in the window: before the code is made, the walls are taken away.

## Save for other graphs

{^containers!for other graphs}Give it a good name, and choose *Save for other graphs* in the menu *Container*. Then it is in the list of modules, under *containers*. {containers} are there already, see [[Containers that come with Smie]].

You get a **copy** each time. Changing one doesn't change the others, and not the graphs you made last year. That is on purpose: an old song should sound the same. If you want something that *is* shared, write it as a module.

## Oversampling

{^oversampling}{^aliasing}Select the container, and click on *Oversampling* in the inspector for 2x, 4x or 8x. Everything in it then runs that many times faster than the sound card.

What it is for: distortion makes new, high tones. The ones that are too high for the sample rate come back as false, low ones, and it sounds harsh and out of tune. That is *aliasing*. With oversampling there is room for them, and they are taken away before the sound goes out again. 4x is usually enough. It costs about that many times more, for what is inside.

`clean_drive` uses it. Put `drive`, `fold`, `shaper`, `crush` or fast FM in a container of your own to get the same.

Notes, voices, and the modules that go in and out of the plugin are never faster, also when they are inside. A signal can't go out of the container and then back in again.

## On and off

{^containers!on and off}{^bypass}Click on *On and off* in the inspector, and the container gets a switch. When it is off, what is inside uses almost nothing of the processor, and the sound either stops, or goes past it. It fades, so there are no clicks. The switch is a pin called `on`, so a wire can turn it too: `lanes`, a key, or a clock.

Good for a plugin with many effects, where most of them are off.

## One of several

{^containers!choose one of several}{^choice}Say you want an oscillator that is either a wavetable or a string. Select both, and press **Ctrl+Alt+G** (*Choose between them*). They are put in a container with a list of their names, and only the one that is chosen runs. The others use almost nothing of the processor. Click on `knob` for `choice`, and the plugin gets the list too.

- **One more:** open the container and put a module in. It is connected by itself, and is last in the list. Or begin with `choice` from the list of containers, which is empty.
- **More than one module for each:** modules that are connected to each other count as one, and get a container of their own.
- **Names and order:** inside, the inspector shows what it chooses between. Click on a name to hear it, and move it with the arrows. The name in the list is the name of the module.
- **Help for one of them:** a module inside that only one of them uses, like an `lfo`, is off together with it.

It fades in 5 ms from one to the other, also in the middle of a note. The choice is a pin called `choice`, so a wire can choose too: one sound for low keys, and another for high ones. Add new ones last if the plugin is used in a song already, because the song remembers the number. Example: `kinds`.

## Many of the same

{^containers!many of the same}{^unison}{^copies}One saw is thin. Eight of them, a little out of tune, are a wall. Select what you want more of, and press **Ctrl+Alt+M** (*Many of these*). It is put in a container that runs several of it at the same time, and you can see it on the box: there are more behind it.

- **How many:** turn `copies`. It can be a knob on the plugin, or come from a wire. The most there can be is chosen under *Copies* in the inspector, from 2 to 16.
- **Different from each other:** copies that are exactly the same are only louder. So an oscillator gets a `copy_tune` in front of it at once, that tunes each of them a little differently. Waves also begin at different places, and noise and other random things are different, by themselves.
- **From left to right:** put `copy_pan` last, and connect its two outputs to the box called *out*.
- **Your own way:** `copy` has numbers that are different in each copy. Connect them to a cutoff, an attack, a delay time, or anything else. If there is no oscillator among what you selected, one of these is there when you open the container.
- **Bells:** `copy_tones` gives each of them its own overtone. In front of a `resonator`, that is a bell, a string or a metal bar.

All the knobs inside turn all of the copies. The sound doesn't get louder with more of them, and nothing clicks when one comes or goes, also in the middle of a note.

Each copy costs as much as the first one. 16 copies with 8 notes is 128 of everything inside, so put the filter after the container, if they can share it. There can be copies inside copies, up to 64 in all.

Examples: `swarm` has a filter and an envelope in each, `chimes` is made of resonators, and `ensemble` makes one player into many. `unison` in the list of containers is a fat saw that is ready to use.

## In any order

{^containers!in any order}{^order of effects}{^signal chain}An echo of something dirty isn't the same as an echo that gets dirty. To find out which one you like, select the effects and press **Ctrl+Alt+O** (*In any order*). They are put in a container with a block for each of them. Drag a block to another place, and that effect comes earlier or later, also while it plays.

- **It sounds like before**, until you move something. The blocks begin in the order the wires had.
- **On the plugin:** click on `knob` beside `order`, and the blocks are on the front. The DAW has it as one parameter, with the whole order as text, so it can be automated.
- **One more:** open the container and put an effect in. It is connected by itself, and gets the last place. Or begin with `order` from the list of containers, which is empty.
- **Inside:** each effect is connected to the box called *in* and the box called *out*, and not to the others. The number on it is the place it has now, and the inspector has a list with arrows.
- **Things that belong together:** two or more modules that only make sense together, like a clean sound mixed with a dirty one, get a container of their own and move as one. So do a left and a right of the same kind.
- **Back again:** *Any order* in the inspector, or **Ctrl+Shift+G**, makes ordinary wires of it, in the order you ended up with.

When something moves, it is silent for a moment, about a hundredth of a second, so it doesn't click. The effects are not later than with ordinary wires. There can be up to 8. `order` is a pin too, so a clock or a slow lfo can change it. Add new ones last if the plugin is used in a song already, because the song remembers a number.

`effect_order` does something like this for effects that are connected outside of it. It has a switch for each effect, and shows how loud each of them is. Example: `pedals`.
