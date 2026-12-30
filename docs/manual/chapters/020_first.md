# First steps

{^first sound}You make a synth, then an effect, then a module of your own in C, and then a plugin you can use in the DAW. It takes less than half an hour, and you need nothing but Smie. If it isn't installed yet, go to [[Installing Smie]] first, it is one command.

## A first sound

Put **Smie Synth** on an instrument track in the DAW. Or without a DAW, in the Smie folder:

    build/smie --config smie_synth

Turn the volume down a little first. New synths can be loud.

1. Click **New** in the toolbar, and then *New instrument*. You get a small synth.
2. Click a key on the piano at the bottom. After that the letters work too: Z to M is one octave, and Q to P the next.
3. Write `ladder` in the search field on the left. It is a filter. Drag it into the graph, and drop it beside *volume*.
4. Drag a wire from *out* on `vca` to *in* on `ladder1`, and one from *out* on `ladder1` to *in* on `volume`. An input has only one wire, so the old one goes away.
5. Play, and drag the knob *cutoff* on the filter up and down.

![the graph, with notes, saw, envelope, vca, ladder, ring, volume and out](pictures/guide_graph.png)

What you have now:

- `notes` tells which key is down. **Blue** wires are values, like the pitch. **Orange** wires are sound, and other things that move fast.
- `saw` makes the sound, `envelope` opens and closes it, and `vca` multiplies the two.
- The modules look like small stacks of cards, because there is one for each key you hold down. `audio_out` adds them together. If you want an effect like a delay after them, put `voices` before it. Then there is one delay, and not one for each key.

If something goes wrong, **Undo** (Ctrl+Z) goes back, one step at a time. F shows the whole graph, and the line at the bottom tells what the mouse is over.

**Five things to try before you read on:**

1. Hold a key and drag *out* from another `saw` to... nowhere. Drop it on the empty background. You get a list of what fits.
2. Put a `chorus` between the filter and the volume. Then a `reverb`. Then put `voices` before the reverb, and see the stacks disappear.
3. Press K with the envelope selected. The knobs come and go.
4. Put an `lfo` in the graph, and drop its wire on *mod* on the filter. Turn `depth` on the lfo to 800.
5. Press Undo until it is as it was. Then Redo, all the way back.

## A first effect

Use **Smie** for this, on a track with sound. It begins as a wire from in to out, so you hear nothing new. (When Smie runs by itself, the inputs aren't connected to anything, so a microphone doesn't begin to howl. Choose one with *Sound in...* in the menu *Sound*.)

1. Drag `delay` into the graph, and connect *left* on `in` to it.
2. Drag `mix` in. *left* from `in` goes to *a*, and *out* from the delay to *b*. *out* on the mix goes to *left* on `out`. (*right* follows *left* when nothing is connected to it.)
3. Now you have one echo. To get more, connect *out* from the mix to the delay, instead of the sound that comes in. It is a loop now: put a `gain` in it, at 0.6, or it never ends.
4. And here is the point of a modular: put something else in the loop as well. A `filter`, a `drive`, a `pitch_shift`. Each echo goes through it once more than the one before.

There is a finished one of these in [[Things to build]], called *dub echo*.

## A first module

{^module!the first one}Press **Ctrl+M**. The editor opens, with a small module that works. Replace all of it with this:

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

Press **Ctrl+S**. Now `ring` is in the list of modules, and it is the file `modules/ring.mod`. Click the tab *Graph*, search for `ring`, and put it between the filter and the volume.

Play, and turn *freq*. Then go back to the editor, change something, and save. You hear it at once. Take away a semicolon and save, to see what a mistake looks like:

![the editor with a red line, which says expected ',' or ';' before 'out'](pictures/guide_module.png)

The sound goes on with the version that worked. C often notices a missing semicolon on the line after it.

To see how other modules are made, select one and press Enter. *Make a variant* in the menu *Module* gives you a copy to change. Everything a module can have is in [[Writing modules]].

## A first plugin

1. Click on `ladder1`. In the panel on the right, click **knob** beside *cutoff*. Do the same with *freq* on `ring1`. These are the knobs the plugin has in the DAW.
2. Click on the background of the graph. The panel on the right is about the plugin now. Write a name, and who made it. Further down you can give the knobs better names.
3. Click **Front**, to see what the window of the plugin looks like. *Edit* lets you move things around, and use pictures for the knobs.
4. If you like: turn the knobs in the panel *Knobs* until you have a good sound, click the button above them, and *Save as new*. That is a preset, and the DAW shows it.
5. **Save** (Ctrl+S). It is a small text file in `graphs/`.
6. Click **Export CLAP** or **Export VST3**. The line at the bottom says when it is done, and where the plugin is.

![the front, with the name Broken Radio and the knobs Cutoff and Radio](pictures/guide_front.png)

Let the DAW look for new plugins, and put it on an instrument track. It doesn't need Smie, so you can give it to others.

The **id** in the panel must be different for every plugin. It is made from the name, unless you write one. Don't change it when others have begun to use the plugin, because it is how the DAW finds it again. So if you want to change the name later, write the id there first.

## Where to go from here

Open the examples with **Open** (Ctrl+O), and take them apart. There are {examples} of them, with pictures, in [[Example instruments]], [[Example effects]] and [[Other examples]]. Then build some of the ones in [[Things to build]], from an empty graph. After three of them you no longer need the book for that.
