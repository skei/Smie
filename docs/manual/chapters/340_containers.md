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
