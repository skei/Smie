# A short guide to Smie

You make a synth, then a module of your own in C, and then a plugin you can use in the DAW. It takes a few minutes, and you need nothing but Smie.
How to install Smie, and all it can do, is in [../README.md](../README.md).

## 1. A first sound

    build/smie --config smie_synth

In the DAW it is **Smie Synth**, on an instrument track. Turn the volume down a little first.

1. Click **New** in the toolbar, and then *New instrument*. You get a small synth.
2. Click a key on the piano at the bottom. After that the letters work too: Z to M is one octave, and Q to P the next.
3. Write `ladder` in the search field on the left. It is a filter. Drag it into the graph, and drop it beside *volume*.
4. Drag a wire from *out* on `vca` to *in* on `ladder1`, and one from *out* on `ladder1` to *in* on `volume`. An input has only one wire, so the old one goes away.
5. Play, and drag the knob *cutoff* on the filter up and down.

What you have now:

- `notes` tells which key is down. **Blue** wires are values, like the pitch. **Orange** wires are sound, and other things that move fast.
- `saw` makes the sound, `envelope` opens and closes it, and `vca` multiplies the two.
- The modules look like small stacks of cards, because there is one for each key you hold down. `audio_out` adds them together.
  If you want an effect like a delay after them, put `voices` before it. Then there is one delay, and not one for each key.

If something goes wrong, **Undo** (Ctrl+Z) goes back as many steps as you like. F shows the whole graph, and the line at the bottom tells what the mouse is over.

## 2. A first module

Press **Ctrl+M**. The editor opens, with a small module that works. Replace all of it with this:

```
# multiplies the sound with a sine wave, like a bell or a broken radio

module ring
group effects
in signal in
in param freq = 200 min 1 max 2000 unit Hz scale log
in param amount = 1
out signal out
state:
    float phase;
sample:
    s.phase += freq / sr;
    if (s.phase >= 1.0f) s.phase -= 1.0f;
    float wave = sinf(6.2831853f * s.phase);
    out = in + (in * wave - in) * amount;
```

- The first lines say what goes in and out. A `param` gets a knob, and goes from 0 to 1 if you don't say anything else.
- `state:` is what the module remembers from one sample to the next. In the code it is `s.` and the name, and it is 0 to begin with.
- `sample:` is ordinary C, and runs once for each sample. `sr` is the sample rate.

Press **Ctrl+S**. Now `ring` is in the list of modules, and it is the file `modules/ring.mod`. Click the tab *Graph*, search for `ring`, and put it between `ladder1` and `volume`, the same way as the filter.

![the graph, with notes, saw, envelope, vca, ladder, ring, volume and out](pictures/guide_graph.png)

Play, and turn *freq*. Then go back to the editor, change something, and save. You hear it at once.

Take away a semicolon and save, to see what a mistake looks like:

![the editor with a red line, which says expected ',' or ';' before 'out'](pictures/guide_module.png)

The sound goes on with the version that worked. C often notices a missing semicolon on the line after it.

To see how other modules are made, select one and press Enter. *Make a variant* in the menu *Module* gives you a copy to change.
Everything a module can have is in [modules.md](modules.md).

## 3. A first plugin

1. Click on `ladder1`. In the panel on the right, click **knob** beside *cutoff*. Do the same with *freq* on `ring1`. These are the knobs the plugin has in the DAW.
2. Click on the background of the graph. The panel on the right is about the plugin now. Write a name, and who made it. Further down you can give the knobs better names.
3. Click **Front**, to see what the window of the plugin looks like. *Edit* lets you move things around, and use pictures for the knobs.
4. If you like: turn the knobs in the panel *Knobs* until you have a good sound, click the button above them, and *Save as new*. That is a preset, and the DAW shows it.
5. **Save** (Ctrl+S). It is a small text file in `graphs/`.
6. Click **Export CLAP** or **Export VST3**. The line at the bottom says when it is done, and where the plugin is.

![the front, with the name Broken Radio and the knobs Cutoff and Radio](pictures/guide_front.png)

Let the DAW look for new plugins, and put it on an instrument track. It doesn't need Smie, so you can give it to others.

The **id** in the panel must be different for every plugin. It is made from the name, unless you write one. Don't change it when others have begun to use the plugin,
because it is how the DAW finds it again. So if you want to change the name later, write the id there first.

## 4. An effect

Click **New**, and *New effect*: only a wire from in to out. Put `ring` on it, and you have a broken radio for all kinds of sounds.
The filter `ladder` has one sound in and one out, and so has `ring`. For stereo, use one for left and one for right.

In the DAW, use **Smie** for this, on a track with sound. In `build/smie` the inputs are not connected to anything, so a microphone doesn't begin to howl.
Choose one with *Sound in...* in the menu *Sound*.

## If something is wrong

| | |
|---|---|
| no sound, and "jack or pipewire isn't running" at the bottom | `build/smie` plays through JACK or PipeWire. Start one of them, or use Smie in the DAW |
| the sound comes out of the wrong place | in the menu *Sound*, *Sound out...* has the sound cards |
| the knobs on the keyboard do nothing in `build/smie` | *Sound*, *Knobs on the keyboard*, *Learn the knobs*. In a DAW, the DAW decides what they do |
| a sequencer has the wrong tempo | in the DAW it follows the song. In `build/smie`, click on the tempo at the top, or use the wheel there |
| the letters don't play | click on the piano first. The orange line on a tab shows which panel has the keyboard |
| a shortcut does something in the DAW instead | click in Smie first. Shortcuts can be changed, in the menu View |
| a red message | click it, to go to the place it is about |
| a panel is gone | it is in the menu View. *Reset layout* puts everything back |
| the DAW doesn't find the plugin | look at the folder in the last message, and see if the DAW looks there. For Bitwig, see [the README](../README.md#if-bitwig-cant-load-a-plugin) |

## Where to go from here

Open an example with **Open** (Ctrl+O), and see how it is made:

| example | shows |
|---|---|
| `synth`, `pad`, `lead` | synths, from small to large |
| `compressor`, `gate`, `limiter` | effects that you drag in, right on the picture of the sound |
| `equalizer`, `echoes`, `shaper` | the same: dots on the spectrum, echoes to move, and a curve to bend |
| `timeline` | messes up a loop, with blocks that you draw, in eight patterns. `lanes` is the same picture for turning your own effects on and off. *Random* draws new blocks |
| `dictator` | the same lanes, and one slider that goes through all of them |
| `multiband`, `layers` | the sound in parts, from low to high, with lines to drag between them: a compressor for each, or an effect for each |
| `sweep` | one filter of seven kinds, chosen from a list, and moved by the song |
| `jump`, `time` | the last beats, to jump around in, or with time drawn as a curve |
| `echo`, `space`, `duck`, `amp`, `glitch` | more effects |
| `drums`, `beat`, `arp`, `chords` | drums, and things that play by themselves or make notes |
| `samples`, `waves` | sound files and wavetables |
| `scrub` | a sound file that you drag through |
| `terrain` | a landscape that is the sound, and a loop in it to drag |
| `hand` | a pad to drag in, or a dot that walks along a path you draw, and curves to bend. The modules `xy_pad`, `range`, `bend` and `curve_points` can be used for anything |
| `octaves`, `broken` | nine octaves to drag in, the hits apart from the rest, and a sound that falls apart |
| `follow` | listens to a drum loop, plays along, and finds the beat |
| `robot`, `tuned`, `bells` | effects that are played from the keyboard, or work on frequencies |
| `shadow` | somebody who sings together with you, and a smaller or larger head |

- What Smie can't do, or does in a way you may not expect, and why: [caveats.md](caveats.md)
- Boxes with modules in them, knobs in the graph, and the front: [../README.md](../README.md)
- All the modules, and what they do: [module-list.md](module-list.md)
- How to make modules: [modules.md](modules.md)
- Make Smie look and work your way: *Make it your own* and *Write extensions* in [the README](../README.md)
