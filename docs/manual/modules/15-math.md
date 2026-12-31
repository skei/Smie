# math

Plus, minus and times. It sounds like school, but this is where the graphs get their own ideas. All of them are one line of C, so they cost almost nothing.

They work on sounds and on numbers alike. If only params come in, what comes out is a param too, and the wire turns blue and dashed by itself.

If you write three of these after each other, think about a module of your own: `out = (a + b) * 0.5f;` is easier to read than two boxes.

## add
@setup notes.freq > saw.freq; notes.freq > sine.freq; saw.out > add.a; sine.out > add.b; !voice add.out
Two signals added together. For sounds it is a mixer with two inputs. For control signals it means *both at the same time*: an lfo plus an envelope into the same cutoff.

## subtract
@setup audio_in.left > filter.in; audio_in.left > subtract.a; filter.low > subtract.b; subtract.out > audio_out.left
`a` minus `b`. The best use of it is to find out what an effect *does*: take the sound itself from what comes out, and only the difference is left. In the picture everything the filter keeps is taken away, and what you hear is what it removes.

## multiply
@setup notes.freq > sine.freq; notes.freq > transpose.freq; transpose.out > other:sine.freq; sine.out > multiply.a; other.out > multiply.b; !voice multiply.out
@set transpose.semitones=8.3
One signal times another. With an envelope on one side it is a volume that moves, what a synth calls a VCA, and it is in nearly every picture in this book.

With a *sound* on both sides it is ring modulation: out come the sum and the difference of all the tones, and none of the tones themselves. Robots, bells and radio.
@more ringmod

## divide
@setup notes.freq > divide.a; two:number.out > divide.b; divide.out > sine.freq; !voice sine.out
@set two.value=2
`a` divided by `b`, and 0 when `b` is 0, so nothing explodes. A frequency divided by 2 is an octave down. 1 divided by a frequency is how long the wave is.

## minimum
@setup notes.freq > saw.freq; notes.freq > transpose.freq; transpose.out > other:saw.freq; saw.out > minimum.a; other.out > minimum.b; !voice minimum.out
@set transpose.semitones=7
The lowest of the two, in each sample. For numbers it is a limit that can move. For two waves it is a strange and useful mix: harder than `add`, softer than `multiply`.

## maximum
@setup notes.freq > saw.freq; notes.freq > transpose.freq; transpose.out > other:saw.freq; saw.out > maximum.a; other.out > maximum.b; !voice maximum.out
@set transpose.semitones=12
The highest of the two. Two gates through it are an *or*: open when at least one is open. Two envelopes: the one that is louder wins.

## absolute
@setup notes.freq > transpose.freq; transpose.out > sine.freq; sine.out > absolute.in; absolute.out > dc_blocker.in; !voice dc_blocker.out
@set transpose.semitones=-12
Without the minus: -0.5 and 0.5 are both 0.5. On a sound, the lower half of the wave is folded up, so everything happens twice as often, and it is an octave higher. This is what is inside an octave pedal for guitar. Put `dc_blocker` after it, because nothing is below 0 any more.
@more rectifier

## compare
@setup lfo.out > compare.a; compare.out > envelope.gate; noise.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set lfo.rate=2 envelope.decay=0.1 envelope.sustain=0 gain.gain=0.2
1 when `a` is larger than `b`, else 0. It makes a gate of anything: a sound that gets loud, an lfo that passes a line, a key above another.

With nothing connected to `b`, it compares with 0. A `random` into `a`, and a `knob` into `b`, is a gate that opens by chance, and the knob is how often.

## limit
@setup lfo.out > limit.in; limit.out > chart.in; chart.out > scale.in; scale.out > saw.freq; saw.out > gain.in; gain.out > audio_out.left
@set lfo.depth=2 limit.low=-1 limit.high=1 scale.from_low=-1 scale.to_low=110 scale.to_high=220 gain.gain=0.15 chart.low=-2 chart.high=2
Never less than `low`, never more than `high`. For keeping a number where it is safe. In the picture an lfo is cut flat, and rests at both ends.

On a sound it is hard clipping, the roughest distortion there is.

## scale
@setup lfo.out > scale.in; scale.out > pulse.width; pulse.out > gain.in; gain.out > audio_out.left
@set scale.from_low=-1 scale.from_high=1 scale.to_low=0.1 scale.to_high=0.5 lfo.rate=0.5 gain.gain=0.2
From one range to another. It is the most useful module in this group: an lfo goes from -1 to 1, and the width of a pulse wants 0.1 to 0.5. Write down both, and it is done.

It can turn around, with `to_high` less than `to_low`. It doesn't stop at the ends: put `limit` after it if what comes in can go outside.

**Good to know**

- It is a straight line. For a frequency that should feel even from low to high, go through `transpose` instead, in semitones.

## curve
@setup notes.velocity > curve.in; notes.freq > saw.freq; saw.out > vel:multiply.a; curve.out > vel.b; !voice vel.out
@set curve.curve=2
Bends something that goes from 0 to 1. Above 1 it begins slowly, and below 1 it begins fast. 0 stays 0, and 1 stays 1.

Made for things that feel wrong: a keyboard where you have to hit too hard (0.5), or a fade that is over at once (3). In the picture it is the velocity.

## bend
@setup notes.freq > saw.freq; notes.gate > envelope.gate; envelope.out > bend.in; saw.out > vca:multiply.a; bend.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set bend.bend=-0.5 envelope.attack=0.4 envelope.decay=0.6 envelope.release=0.5 level.gain=0.3
`curve` with a picture: drag up and down in it. Above 0 is fast at the start (logarithmic), below 0 slow at the start (exponential), and 0 is straight. `way` turns it around, so 0 becomes 1 and 1 becomes 0.

Everything that goes from 0 to 1 can go through it: an envelope that feels too stiff, a mod wheel where nothing happens until the last bit, a velocity that is too hard to play softly. In a mixer it is the shape of a fader.
@more adsr

## curve_points
@setup phasor.phase > curve_points.in; curve_points.out > vca:multiply.a; audio_in.left > vca.b; vca.out > audio_out.left
@set phasor.freq=2
@values curve_points point_x 0 0.12 0.35 0.5 0.62 1
@values curve_points point_y 0 1 0.25 0.7 0.1 0
@values curve_points bend 0.4 -0.5 0.3 -0.4 0
@values curve_points points 6
A curve that you draw. What comes in is how far to the right, from 0 to 1, and the height of the curve there comes out, between `low` and `high`. Click for a new point, drag it, and drag the line between two points to bend it. A double-click takes a point away. `line` on *soft* gives one round curve through all of them.

It is one small idea with many uses:

- After a `phasor` or an `lfo`, it is an **lfo with any shape**, as in the picture, where it is a tremolo.
- After an `envelope`, a `knob` or a velocity, it is **how that feels**.
- After a sound (with `scale`, so -1 to 1 becomes 0 to 1), it is a **waveshaper**.
- After a `follower`, and multiplied with the sound, it is a **compressor**, or whatever happens when you draw one upside down.

`curve` is all of the curve at once, in a yellow wire.
@more waveshaper

## round
@setup notes.freq > transpose.freq; lfo.out > round.in; round.out > transpose.semitones; transpose.out > saw.freq; !voice saw.out
@set lfo.rate=0.5 lfo.depth=12 round.step=1
To the nearest step. 1 gives whole numbers. An lfo in semitones through this is a scale up and down, as in the picture. With `step` 7 it is fifths, and with 0.25 it is quarter tones.

## smooth
@setup clock.gate > smooth.in; smooth.out > vca:multiply.a; saw.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set clock.beats=0.5 smooth.time=30 saw.freq=110 gain.gain=0.2
Makes steps and fast changes slower. Use it where something clicks: after a gate, a `steps`, a `button`. With a longer time it is a glide.

`time` is in ms, and the way there is a curve: after that time about two thirds of the way is done.

## surface
@setup xy_pad.x_out > surface.x; xy_pad.y_out > surface.y; surface.out > filter.cutoff; audio_in.left > filter.in; filter.low > audio_out.left
@set surface.low=100 surface.high=8000 surface.start=1 xy_pad.x=0.6 xy_pad.y=0.3 filter.resonance=0.5
A piece of ground, seen from the front. `x` is how far to the right, `y` is how far in, and what comes out is how high it is there: `low` at the bottom and `high` at the top. Pull the points up and down to shape it. `points` is how many there are in each direction, and the shape stays when you change it.

It is `curve_points` with one more direction. Connect the same pad to several surfaces, and one finger moves everything at once, each thing in its own way.

**Try this**

- A `random` with some `smooth` to each of the inputs: something that never repeats, but only goes where you have made a road.
- `velocity` to `x` and the key, through a `scale`, to `y`: how hard and how high you play decide together how bright it is.
- `start` on *stairs* and `soft` off: a finger that chooses between a few places.
- Double-click beside the points, and it begins again.

See `examples/instruments/finger`.
@more bilinear vectorsynth
