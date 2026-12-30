# in and out

These four are the doors between your graph and the rest of the world. Everything else happens between them.

How many inputs a plugin has is decided by its type, and not by the graph. In an effect, `audio_in` is what the track plays. In an instrument it is silent, because a DAW doesn't send audio to the main input of an instrument, but `side_in` works in both. In a plugin that you export, the DAW only sees the extra ports when the graph uses them.

If you know Reaktor, these are the audio ports of the ensemble. In Pure Data they are `adc~` and `dac~`, and in SynthEdit the *Sound In* and *Sound Out*. A difference is that you can have several `audio_out`: they are added together, so you don't have to draw all wires to the same place.

## audio_in
@setup audio_in.left > spectrum.in; audio_in.left > audio_out.left; audio_in.right > audio_out.right
The sound from the track, before anything has happened to it. Both sides are always there. If the track is mono, the DAW decides what comes in to `right`, and most of them send the same to both.

When Smie runs as a program of its own, nothing is connected here to begin with, so a microphone and a loudspeaker don't howl at each other. Choose where the sound comes from in the menu *Sound*, or start with `--in auto`.

**Try this**

- One wire from `left` to `audio_out`, and nothing else, is the smallest effect there is. It is a good place to begin, and you hear at once when you put something in between.
- Use only `left`, and leave the rest of the graph in mono until the last module, like `pan` or `reverb`. It is less work for the processor, and much easier to read.
@more jack pipewire

## audio_out
@setup sine.out > gain.in; gain.out > audio_out.left
@set gain.gain=0.2
What goes in here is heard. Connect only `left`, and it comes out in both ears. This is a small rule you will meet everywhere in Smie: a `right` that isn't connected gets the same as `left`.

Sound from *all* voices is added together here, if there is no `voices` module before it. That is why the smallest synth needs neither a mixer nor a `voices`.

**Good to know**

- Everything from -1 to 1 is fine. The live plugin has a safety net: it never sends out more than +12 dB, and if a graph gets broken numbers it is started again. An exported plugin is as loud as you made it, so look at a `meter` before you give it to someone.
- Several `audio_out` in a graph are added together. One beside each part of the graph often looks better than one with long wires to it.

## extra_out
@setup kick:notes.gate > drum:envelope.gate; drum.out > kick_vca:multiply.a; body:sine.out > kick_vca.b; kick_vca.out > extra_out.left; body.out > quiet:gain.in; quiet.out > audio_out.left
@set body.freq=60 quiet.gain=0.1
More outputs, so the DAW can treat parts of the plugin separately: the snare gets its own reverb, or the bass goes around the compressor. `number` says which one, from 2 to 8. The ordinary `audio_out` is number 1.

In the DAW they show up as extra outputs of the plugin. In Bitwig, open the plugin's box in the device chain and add the chains it offers. In Reaper it is the pin connector, and routing to other tracks.

**Good to know**

- The live Smie plugins always have all eight pairs, because a DAW can't get new ones while a plugin runs. An exported plugin only has the ones that are used.
- What you send here is not heard in `audio_out` too, unless you connect it to both.

See `examples/instruments/drums` for three drums with their own outputs.

## side_in
@setup audio_in.left > compressor.left; audio_in.right > compressor.right; side_in.left > compressor.listen_left; compressor.left_out > audio_out.left; compressor.right_out > audio_out.right
A second sound from the DAW, called *Sidechain* there. Nothing is heard from it by itself: it is something for the rest of the graph to listen to. The classic use is a bass that makes room for a kick drum, as in the picture: the kick comes in here, and the compressor turns down the bass.

**Try this**

- A voice here and a synth in `audio_in`, and then a `vocoder`: the synth talks.
- `follower` on this, and out to the cutoff of a filter. Now the drum track opens the filter on the pad.
- In an *instrument* this is the only way to get audio in, so you can build a synth that is played from the keyboard and changed by a sound.
- `convolution_live` with this as the room: one track played through another.

See `examples/effects/duck`.
@more sidechain
