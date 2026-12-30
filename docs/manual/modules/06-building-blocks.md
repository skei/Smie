# building blocks

The smallest pieces: one sample of memory, one jump that is made smoother. Reaktor Core and Pure Data are made of things of this size. In Smie you can use them in the graph, but you often don't have to, because the same thing is one line of C in a module of your own. Use what you like best. To see how something works, the graph is best, and to make something fast, the module is.

## polyblep
@setup notes.freq > phasor.freq; phasor.phase > shape_saw.phase; shape_saw.out > polyblep.in; phasor.phase > polyblep.phase; phasor.step > polyblep.step; !voice polyblep.out
A wave that jumps has overtones all the way up, and the ones that are too high for the computer come back down as tones that don't belong there. That is aliasing. This module moves the sample before the jump and the one after it a little, and most of it is gone.

`jump` is how far the wave jumps: -2 for a saw, 2 where a pulse goes up, and -2 where it goes down. Use one for each jump, and move the phase with `phase_shift`, so the jump is where the phase starts over.
@more polyblep aliasing

## polyblamp
@setup notes.freq > phasor.freq; phasor.phase > shape_triangle.phase; phasor.phase > top:phase_shift.phase; phasor.phase > bottom:phase_shift.phase; shape_triangle.out > corner1:polyblamp.in; top.out > corner1.phase; phasor.step > corner1.step; corner1.out > corner2:polyblamp.in; bottom.out > corner2.phase; phasor.step > corner2.step; !voice corner2.out
@set top.shift=0.75 bottom.shift=0.25 corner1.bend=-8 corner2.bend=8
The same for a wave with a *corner*, like a triangle, where nothing jumps but the direction changes. The aliasing from a corner is much weaker than from a jump, so you hear this only on high notes.

`bend` is how much steeper the wave gets, counted for a whole wave. A triangle goes 4 up and then 4 down, so it changes by 8 in each corner. The picture has both of them.
@more polyblamp

## smooth_jumps
@setup notes.freq > first:phasor.freq; notes.freq > transpose.freq; transpose.out > phasor.freq; first.wrap > phasor.sync; phasor.phase > shape_saw.phase; shape_saw.out > smooth_jumps.in; phasor.wrap > smooth_jumps.wrap; !voice smooth_jumps.out
@set transpose.semitones=7
Less aliasing in a wave that jumps, also when no jump is like the last one. It isn't told how far the wave jumps. It waits until it has happened, and measures. So it works with hard sync, as in the picture, with waves from files, and with anything else, as long as `wrap` tells it when.

It is two samples late, because it has to see what comes after the jump.
@more hardsync polyblep

## one_pole
@setup audio_in.left > one_pole.in; one_pole.low > audio_out.left
@set one_pole.cutoff=2000
The simplest filter there is, 6 dB per octave: each sample goes a part of the way to the next. `low` and `high` are the same as what came in when they are added together again, so it is also the cheapest way to split a sound in two.

Good for a little less treble in a feedback loop, and for making control signals softer.
@more onepole

## slope
@setup audio_in.left > slope.in; slope.out > gain.in; gain.out > audio_out.left
@set gain.gain=2
How much the signal has changed since the last sample. In math that is the derivative. As a sound it is a very thin highpass filter, and as a control signal it tells how fast something moves: a `follower` through this is positive only when the sound gets louder.

## integrate
@setup square:pulse.out > gain.in; gain.out > integrate.in; integrate.out > audio_out.left
@set square.freq=110 gain.gain=0.003
Adds all the samples together, the opposite of `slope`. A square becomes a triangle, as in the picture, and `noise` becomes a random walk.

`keep` a little under 1 makes sure that it finds its way back to 0. With exactly 1 it remembers everything for ever, and small mistakes too.
