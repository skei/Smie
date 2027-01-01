# mixing

Small boxes for adding, choosing and placing. You will use `gain` and `mix` in every graph you ever make.

In Smie signals are not added together by drawing two wires to the same pin, as in Pure Data. A pin has room for one wire, and `mix`, `add` or `voices` does the adding. You see in the graph where things meet, and it is easy to put a knob there.

## gain
@setup audio_in.left > gain.in; gain.out > audio_out.left
@set gain.gain=0.7
How loud. 0 is silence, 1 is as it was, and 2 is twice as much, or 6 dB. It moves to a new value in about 10 ms, so it doesn't click.

For something that changes all the time, like an envelope, use `multiply`. This one is for the knob.

## volume
@setup !fx volume
@set volume.level=-6
How loud, in dB, for both sides at once. All the way down is silence. dB are nicer to the ear than plain numbers: 6 dB is a clear step, wherever you begin. Good as the last thing in a graph, with a knob on the front called *Volume*.
@more decibel

## matrix
@setup lfo.out > matrix.in1; audio_in.left > follower.in; follower.out > matrix.in2; matrix.out1 > pan.mod; matrix.out2 > ladder.mod; audio_in.left > ladder.in; ladder.out > pan.in; pan.left > audio_out.left; pan.right > audio_out.right
@set lfo.rate=0.5 follower.amount=2000 ladder.cutoff=400
Four in, four out, and squares to click: what goes where. Each row is something that comes in, and each column something that goes out. Several in a column are added together.

It is a mixing desk for sounds, and a simple modulation matrix. `mod_matrix` is the large one, with an amount in each square. Connect the things that move to the rows, and the things that can be moved to the columns, and try combinations with a click instead of a wire. With `fade` at some seconds, the sounds float from one place to another.

The columns that go to a cutoff want large numbers, and the ones to a pan small ones, so put an `amount` after those that need it. The example `patchbay` does that.

## effect_order
@setup audio_in.left > effect_order.left; audio_in.right > effect_order.right; effect_order.send1_left > eq.in; eq.out > effect_order.back1_left; effect_order.send2_left > drive.in; drive.out > effect_order.back2_left; effect_order.send3_left > chorus.left; chorus.left_out > effect_order.back3_left; effect_order.left_out > audio_out.left; effect_order.right_out > audio_out.right
@hide eq drive chorus
Up to four effects after each other, in an order you drag, like the tabs in an editor. Is the equalizer best before the compressor, or after it? Now it takes one second to find out.

Connect `send1` to an effect, and what comes out of the effect to `back1`. The same for the others. The blocks get their names from what is connected, and a `send` can go to a whole container, or to several modules in a row.

- The dot on a block turns the effect off, and so does a double-click on the block.
- The line at the bottom of each block is how loud it is after that one.
- When something moves, everything is silent for about a hundredth of a second, so it doesn't click.
- Each effect makes the sound one sample later. You can't hear that, but don't mix it with the sound from before.

Some orders to try: drive before the filter is an old synth, and after it is a guitar. A reverb before a compressor breathes.

See `examples/effects/order`. A container can do this too, without the extra wires: see [[In any order]].
@more signalchain

## mix
@setup notes.freq > saw.freq; notes.freq > transpose.freq; transpose.out > triangle.freq; saw.out > mix.a; triangle.out > mix.b; !voice mix.out
@set transpose.semitones=-12
Adds up to four signals together. It doesn't make them softer first, so four loud ones are four times as loud. For more than four, put one `mix` after another.

## blend
@setup notes.freq > saw.freq; notes.freq > pulse.freq; saw.out > blend.a; pulse.out > blend.b; !voice blend.out
From one sound to another: 0 is only `a`, and 1 is only `b`. In the picture it is two waves, but most of all it is used for *dry and wet*: the sound itself to `a`, what comes out of the effect to `b`, and the knob is how much effect.

Neither side disappears in the middle, but if `a` and `b` are the same sound, moved a little in time, they can take away parts of each other. Then it is an effect too.

## select
@setup notes.freq > saw.freq; notes.freq > pulse.freq; notes.freq > triangle.freq; notes.freq > sine.freq; saw.out > select.a; pulse.out > select.b; triangle.out > select.c; sine.out > select.d; !voice select.out
@set select.which=1.5
One of four signals, or a mix of two that are beside each other: 1.5 is halfway between a and b. A `steps` into `which` changes the wave for each note.

**Good to know**

- All four are calculated all the time, also the ones you don't hear. When something heavy should rest, put it in a container that can be turned off.

## pan
@setup audio_in.left > pan.in; lfo.out > pan.mod; pan.left > audio_out.left; pan.right > audio_out.right
@set lfo.rate=0.5 lfo.depth=0.8
One sound, somewhere between left (-1) and right (1). It is 1 in the middle, and just as loud everywhere, so moving it doesn't change the mix.

**Try this**

- In a synth, `random` with a rate of 0.02 to `mod`: each note gets... the same place, because every note begins with the same chance. Use the key instead: `freq` through `scale`, and low notes are to the left, as on a piano.

## width
@setup !fx width
@set width.width=1.5
Makes the sound wider, or narrower. 0 is the same in both ears, 1 is as it was, and above that what is different between the ears is made louder.

A sound that is the same in both ears can't get wider by this, whatever the number. Give it a `chorus` first. And listen to your mix at 0 once in a while: that is what a telephone, and half of all bars, will do to it.
@more midside

## copy_pan
For a container with many of the same, see [[Many of the same]]. It puts each copy in its own place, from left to right. Put it last in the container, and connect `left` and `right` to two pins out.

`width` is how far out they go. 0 is all of them in the middle, and 1 is all the way out. The low and the high ones are mixed on both sides, so the sound doesn't lean. When there is only one copy, it is in the middle. Outside of such a container it only makes two of the sound that comes in.
