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
