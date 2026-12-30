# phase

An oscillator is really two things: something that says where we are in the wave, and something that says how the wave looks there. In most synths they are glued together. Here they are two modules, and everything interesting happens between them.

![](phase)

`phasor` goes from 0 to 1, and starts over, once for each wave. The shapes turn that into a wave. In between you can bend, fold, mirror, stretch and cut the phase, and because the phasor still starts over at the same time, the note is always the same. Only the tone changes. This is how the Casio CZ synths worked, and much of what is best in Bitwig's Grid.

**Three things to know**

1. `phase` is a signal from 0 to 1. Anything from 0 to 1 is a phase: an `envelope` into `shape_sine` is one single wave, a perfect drum thump.
2. A wave that jumps where the phase starts over has aliasing. Put `polyblep` after it, with `phase` and `step` from the phasor, or `smooth_jumps`, which finds out by itself. They are in *building blocks*.
3. All of them can be put after each other, in any order, and the order matters.

See `examples/instruments/parts`, `phases` and `sync`.

**Compared with others.** This is where Reaktor Core and Pure Data people feel at home: `phasor` is `phasor~`, and `shape_sine` is `cos~`. A difference is that the pieces here know about aliasing, and hand over what is needed (`step`, `wrap`) to do something about it.

## phasor
@setup notes.freq > phasor.freq; phasor.phase > phase_bend.phase; notes.gate > env2:envelope.gate; env2.out > amount.in; amount.out > phase_bend.mod; phase_bend.out > shape_sine.phase; !voice shape_sine.out
@set phase_bend.middle=0.5 amount.amount=-0.45 env2.decay=0.6 env2.sustain=0.1
Where we are in the wave: from 0 to 1, and over again. The picture shows a complete voice: the phasor, something that bends the phase, and a sine. When the envelope bends it, the sine becomes bright, as if a filter opened, but there is no filter.

- `step` is how far it goes in one sample. `polyblep` needs it.
- `wrap` tells that it starts over, and exactly where between two samples. Connect it to `sync` on another phasor, and that is hard sync.
- `sync` can be a gate too, so a wave begins at the same place for each note.
- It can go backwards, with enough `fm`. This is what FM people call *through zero*.

As slow as 0.01 Hz it is something to move other things with: one hundred seconds from 0 to 1.
@more phaseaccumulator hardsync

## phase_bend
@setup notes.freq > phasor.freq; phasor.phase > phase_bend.phase; notes.gate > env2:envelope.gate; env2.out > amount.in; amount.out > phase_bend.mod; phase_bend.out > shape_sine.phase; !voice shape_sine.out
@set phase_bend.middle=0.5 amount.amount=-0.45 env2.decay=0.6
The first half of the wave goes faster, and the last half slower. A sine after it goes from pure to something like a saw, the further `middle` is from 0.5. Casio called it phase distortion, and sold it in 1984 as an answer to Yamaha's FM.

With an envelope into `mod` it is like a filter that opens. It never whistles, and it costs almost nothing.
@more phasedistortion

## phase_curve
@setup notes.freq > phasor.freq; phasor.phase > phase_curve.phase; notes.gate > env2:envelope.gate; env2.out > phase_curve.mod; phase_curve.out > shape_sine.phase; !voice shape_sine.out
@set phase_curve.amount=0 env2.decay=0.7 env2.sustain=0.1
Bends the phase softly, with no corner. Fast first and slow last, or the other way around when `amount` is below 0. Rounder than `phase_bend`, and a bit closer to what a tube or a reed does.

## phase_pinch
@setup notes.freq > phasor.freq; phasor.phase > phase_pinch.phase; notes.gate > env2:envelope.gate; env2.out > phase_pinch.mod; phase_pinch.out > shape_sine.phase; !voice shape_sine.out
@set phase_pinch.amount=0 env2.decay=0.7 env2.sustain=0.1
The middle of the wave gets fast and the ends slow, or the other way around. A sine gets a sharp step in the middle, so it goes towards a square, where `phase_bend` goes towards a saw.

## phase_formant
@setup notes.freq > phasor.freq; phasor.phase > phase_formant.phase; lfo.out > scale.in; scale.out > phase_formant.mod; phase_formant.out > shape_sine.phase; !voice shape_sine.out
@set phase_formant.speed=1 lfo.rate=0.4 scale.from_low=-1 scale.to_high=8
Plays the wave faster, and waits for the rest of the time. The note is the same, but there is a hill among the overtones, and `speed` says where. A mouth does the same thing: it leaves the pitch alone, and moves some hills.

Best with waves that begin and end at 0, like `shape_sine` and `shape_window`. Two of them with different speeds, and it almost says something.
@more formant

## phase_mirror
@setup notes.freq > phasor.freq; phasor.phase > phase_mirror.phase; lfo.out > scale.in; scale.out > phase_mirror.mod; phase_mirror.out > shape_sine.phase; !voice shape_sine.out
@set phase_mirror.times=1 lfo.rate=0.2 scale.from_low=-1 scale.to_high=5
Up through the wave, and then back again. More `times` gives more turns, and since it never jumps, any number sounds good, also 2.37. So this is the one to move freely with an envelope or an `lfo`, and the closest there is to a safe hard sync.

## phase_sine
@setup notes.freq > phasor.freq; phasor.phase > phase_sine.phase; notes.gate > env2:envelope.gate; env2.out > phase_sine.mod; phase_sine.out > shape_sine.phase; !voice shape_sine.out
@set phase_sine.amount=0 phase_sine.times=2 env2.decay=0.8 env2.sustain=0.1
Adds a sine to the phase. With `shape_sine` after it, this is FM as in a DX7, but the second sine is made from the same phase, so it can never drift out of tune. `times` is the ratio, and `amount` is how bright.

Put two after each other, and it is three operators in a row.
@more fmsynthesis

## phase_shift
@setup notes.freq > phasor.freq; phasor.phase > phase_shift.phase; lfo.out > phase_shift.mod; phase_shift.out > shape_saw.phase; phase_shift.out > polyblep.phase; phasor.step > polyblep.step; shape_saw.out > polyblep.in; phasor.phase > saw2:shape_saw.phase; phasor.phase > blep2:polyblep.phase; phasor.step > blep2.step; saw2.out > blep2.in; polyblep.out > subtract.a; blep2.out > subtract.b; !voice subtract.out
@set lfo.rate=0.3 lfo.depth=0.4 phase_shift.shift=0.5
@hide polyblep saw2 blep2
Moves the phase, and keeps it from 0 to 1. A wave that is only moved sounds exactly the same, until you put it together with one that isn't. In the picture one saw is taken from another, and what is left is a pulse. When the shift moves, its width moves. This is how pulse width was done in old hardware, and now you know why it sounds like two oscillators.

With another oscillator into `mod` it is phase modulation, which is what most FM synths really do.
@more phasemodulation pwm

## phase_times
@setup notes.freq > phasor.freq; phasor.phase > phase_times.phase; phasor.step > phase_times.step; phase_times.out > shape_sine.phase; phasor.phase > base:shape_sine.phase; base.out > mix.a; shape_sine.out > mix.b; !voice mix.out
@set phase_times.times=3
Several waves for each one that comes in. One phasor can drive a whole organ this way: 2, 3, 4 and so on, and the overtones never drift apart, because they all come from the same place. `step` goes on to `step_out`, so a `polyblep` after it is still right.
@more drawbar

## phase_sync
@setup notes.freq > phasor.freq; phasor.phase > phase_sync.phase; phasor.step > phase_sync.step; phasor.wrap > phase_sync.wrap; notes.gate > env2:envelope.gate; env2.out > scale.in; scale.out > phase_sync.mod; phase_sync.out > shape_saw.phase; shape_saw.out > smooth_jumps.in; phase_sync.wrap_out > smooth_jumps.wrap; !voice smooth_jumps.out
@set phase_sync.times=1 env2.decay=1 env2.sustain=0.1 scale.to_high=4
As `phase_times`, but any number is allowed: the wave is cut off where the phase starts over. That is hard sync, the screaming lead of the seventies and eighties, with one phasor instead of two.

An envelope into `mod` is the sound itself. Put `smooth_jumps` after the wave, with `wrap_out` to `wrap`, or it gets sharp in the wrong way.
@more hardsync

## phase_reverse
@setup notes.freq > phasor.freq; phasor.phase > phase_reverse.phase; phase_reverse.out > shape_file.phase; !voice shape_file.out
@file shape_file waves growl.wav
The wave backwards. For most waves you hear no difference alone, but you do when something else follows, or beside one that goes forwards.

## shape_sine
@setup notes.freq > phasor.freq; phasor.phase > shape_sine.phase; !voice shape_sine.out
A sine from a phase. The best shape to put after the phase modules, because it adds nothing by itself: all the overtones you hear are made by what comes before it.

## shape_saw
@setup notes.freq > phasor.freq; phasor.phase > shape_saw.phase; shape_saw.out > polyblep.in; phasor.phase > polyblep.phase; phasor.step > polyblep.step; !voice polyblep.out
A line from -1 to 1. It jumps where the phase starts over, so put `polyblep` after it. In the picture you see how: the wave goes into `in`, and `phase` and `step` come from the phasor. That is all `saw` does, taken apart.
@more polyblep

## shape_pulse
@setup notes.freq > phasor.freq; phasor.phase > shape_pulse.phase; shape_pulse.out > up:polyblep.in; phasor.phase > up.phase; phasor.step > up.step; up.out > down:polyblep.in; phasor.phase > phase_shift.phase; phase_shift.out > down.phase; phasor.step > down.step; !voice down.out
@set up.jump=2 down.jump=-2 phase_shift.shift=0.5
1 in the first part of the wave, and -1 in the rest. It has two jumps, one up at 0 and one down at `width`, so it needs two `polyblep`. The second one gets a phase that is moved so the jump is at 0: with `width` at 0.5 the shift is 0.5.

If you move the width, use `smooth_jumps`, or take the ready-made `pulse`.
@more pwm polyblep

## shape_triangle
@setup notes.freq > phasor.freq; phasor.phase > shape_triangle.phase; !voice shape_triangle.out
Up to 1, down to -1, and back to 0. It never jumps, so it needs no `polyblep`. It does have corners, and if you want those perfect too, there is `polyblamp`.

## shape_window
@setup notes.freq > phasor.freq; phasor.phase > shape_window.phase; phasor.phase > phase_sync.phase; phasor.step > phase_sync.step; phasor.wrap > phase_sync.wrap; phase_sync.out > shape_sine.phase; shape_sine.out > ring:multiply.a; shape_window.out > ring.b; !voice ring.out
@set phase_sync.times=4.5
From 0 up to 1, and down again, as soft as it can be (a Hann window, if you have met one). Multiply it with a wave, and nothing is heard where the phase starts over. So everything that is cut off there can be cut off freely.

In the picture a sine that runs 4.5 times as fast is hidden behind it. This is how the CZ synths made their resonance without a filter.
@more window phasedistortion

## shape_file
@setup notes.freq > phasor.freq; phasor.phase > phase_bend.phase; lfo.out > phase_bend.mod; phase_bend.out > shape_file.phase; !voice shape_file.out
@file shape_file waves growl.wav
@set phase_bend.middle=0.5 lfo.rate=0.3 lfo.depth=0.4
Waves from a file, played by a phase, so everything in this group works on them. The same files as in `wavetable_file`: 2048 samples for each wave.

A wavetable through a phase that bends is a good corner to spend an evening in.
@more wavetablesynth
