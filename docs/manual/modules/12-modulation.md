# modulation

Things that move other things. A knob that stands still is a sound. A knob that moves is music, or at least the beginning of it.

![](modulation)

What comes out is an ordinary signal, so all of them can go anywhere: into a signal pin like `mod`, or into any blue param. An envelope into the size of a room, or an lfo into the ratio of an `fm`: there is no list of allowed places, and no modulation matrix.

**How much?** An envelope goes from 0 to 1, and an `lfo` from -1 to 1. A cutoff wants thousands, a pitch wants a few, and a mix wants less than 1. So there is a `depth` on the slow ones, and `amount` and `scale` for the rest.

**Signals and params.** A signal has a new value in each sample. A param has one for each 64 samples, about 1.3 ms, and a signal that goes into a param is read at the end of the block before. For everything a hand or an lfo does, you don't hear it. For moving something as fast as a tone, use the signal pins.

## envelope
@setup notes.gate > envelope.gate; notes.freq > saw.freq; saw.out > multiply.a; envelope.out > multiply.b; envelope.out > chart.in; multiply.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.1 envelope.decay=0.4 envelope.sustain=0.4 envelope.release=0.6 gain.gain=0.3
@set chart.time=2
Goes up when the gate opens, down to the sustain level, and to 0 when the gate closes. `attack`, `decay` and `release` are times, and `sustain` is a level. This has been the shape of most notes in most synths since 1965. Drag the corners in the picture, or turn the knobs.

**Shapes to know**

| sound | attack | decay | sustain | release |
|---|---|---|---|---|
| organ | 0.002 | 0.001 | 1 | 0.02 |
| piano, plucked | 0.002 | 1.5 | 0 | 0.3 |
| strings, pad | 0.8 | 1 | 0.8 | 1.5 |
| brass | 0.06 | 0.2 | 0.7 | 0.1 |
| drum | 0.001 | 0.15 | 0 | 0.15 |

**Good to know**

- It decides how long a note lives. As long as an envelope isn't at 0, the note goes on. So an envelope on only the filter keeps the note alive too.
- The way up is a straight line, and the way down is a curve that gets slower, as when a sound dies in a room. If the way up feels slow, try `contour`, or put `curve` after it.
@more adsr

## contour
@setup notes.gate > contour.gate; notes.freq > saw.freq; saw.out > multiply.a; contour.out > multiply.b; contour.out > chart.in; multiply.out > gain.in; gain.out > audio_out.left
@set contour.attack=0.15 contour.decay=0.2 contour.sustain=0.2 contour.release=0.6 contour.loop=1 gain.gain=0.3
@set chart.time=2
An envelope like in old synths. It begins fast and slows down on the way up too, because it is a capacitor that is filled, or behaves like one. So with the same attack it feels quicker than `envelope`.

With `loop` on it starts again and again while the key is down, and `sustain` is where it turns. Slowly it is an lfo with a shape you have made yourself, and with everything at 0.001 it is an oscillator.
@more adsr

## bent_envelope
@setup notes.gate > bent_envelope.gate; notes.freq > saw.freq; saw.out > multiply.a; bent_envelope.out > multiply.b; bent_envelope.out > chart.in; multiply.out > gain.in; gain.out > audio_out.left
@set bent_envelope.attack=0.3 bent_envelope.hold=0.1 bent_envelope.decay=0.6 bent_envelope.sustain=0.4 bent_envelope.release=0.8 bent_envelope.bend_attack=0.5 gain.gain=0.3
@set chart.time=2
An envelope that you draw. Drag the corners for the times and the level, and drag the *lines* to bend them. Up slowly and then fast is a sound that rushes towards you, and up fast and then slowly is a bow on a string.

**What is different from `envelope`**

- `hold`: it stays at the top for a while. A kick drum with 20 ms of it is much heavier.
- `bend_attack`, `bend_decay` and `bend_release`: 0 is a straight line, below 0 begins fast, and above 0 begins slowly.
- `high` is what the top is. With 24 it goes straight into `semitones`, and with 5000 into a cutoff.
- When you let go, it takes `release` to get to 0, and not a little less or more.
@more adsr

## lfo
@setup notes.freq > transpose.freq; lfo.out > transpose.cents; transpose.out > saw.freq; !voice saw.out
@set lfo.rate=5.5 lfo.depth=15
Slow waves, for modulation. `shape` is 0 sine, 1 triangle, 2 saw and 3 square, and between them is a mix. `depth` is how far it goes, to both sides of 0.

The picture is a vibrato: 5.5 Hz and 15 cents, which is about what singers do.

**Where it goes**

- To a pitch: vibrato. To a level: tremolo. To a filter: the sound of 1999. To a `pan`: a walk from side to side.
- To the `rate` or `depth` of another lfo. Two that move each other never repeat.

**Good to know**

- Between `notes` and `voices` each note has its own, and it begins with the note. Outside, there is only one, and it just goes on.
- For one that follows the song, use `beat_lfo`.
@more lfolink vibrato

## random
@setup notes.freq > transpose.freq; random.out > transpose.cents; transpose.out > saw.freq; !voice saw.out
@set random.rate=3 random.smooth=1 random.depth=12
A new random value now and then. `smooth` at 0 jumps, and at 1 it glides all the way to the next.

A little of it, on the pitch or on a filter, is what makes something sound played and not calculated. The picture is an old oscillator that never quite finds its tone.

**Good to know**

- In voices, every note begins with the same series. So a sequence sounds the same each time you play it, and an export sounds the same as Smie. To make the notes different from each other, use what is different: the key, or the velocity.
@more randomlink

## bars
@setup bars.out > ladder.mod; audio_in.left > ladder.in; ladder.out > audio_out.left
@set bars.high=4000 bars.glide=20 ladder.cutoff=300 ladder.resonance=0.5
A row of bars that you draw, and the sound goes through them in time with the song. Drag across them to draw many with one stroke. `low` and `high` are what the bottom and the top mean, so it can go straight into a cutoff in Hz or a pitch in semitones (with `whole` on).

**Try this**

- `soft` at 1: no steps, but a line from bar to bar. An lfo with exactly the shape you want.
- `glide` at 0 for things that should jump, and 20 to 50 ms for a filter.
- 16 steps in one of them and 12 in another, on different things: they meet again after three bars.
- `follow` on *place*: then it is a table. A knob, an `xy_pad` or the key you hold looks up a value in it.
- `gate` opens at every bar that isn't at the bottom. With `out` to `in_key` it is a sequencer.
- `row` is all of the bars at once, in a yellow wire. To `loud` on `overtones` they are a sound, and `values_at` can read them as fast as you like.

## steps
@setup clock.gate > steps.clock; steps.exact > scale.in; scale.out > transpose.semitones; transpose.out > saw.freq; saw.out > gain.in; gain.out > audio_out.left
@set steps.step1=0 steps.step2=0.25 steps.step3=0.58 steps.step4=1 steps.step5=0.83 steps.step6=0.58 steps.step7=0.25 steps.step8=0.42 scale.to_high=12 transpose.freq=110 gain.gain=0.2
Eight values, one after the other, a new one each time `clock` goes up. A melody, a rhythm of brightness, a pattern of mixes.

`out` slides for a millisecond so it doesn't click, and `exact` jumps right away. Use `exact` for notes: a note that begins in the middle of a slide begins out of tune.

**Good to know**

- The first clock gives step 1. `reset` begins again when it goes up, for example `start` from `clock`.
- Two of them, one with `length` 8 and one with 5, are 40 steps before they repeat.
- To draw notes with the mouse, use `sequencer`.
@more stepsequencer

## trigger
@setup notes.gate > trigger.gate; trigger.out > amount.in; amount.out > resonator.in; notes.freq > resonator.freq; notes.gate > envelope.gate; resonator.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set envelope.sustain=1 envelope.release=2 resonator.ring=1.5 gain.gain=0.5 amount.amount=100
@hide envelope resonator
One short click each time the gate opens. A gate says *how long*, and this only says *now*. For things that ring, like `resonator`, `comb` and `room`.

The click is so short that there isn't much in it, so it goes through an `amount` in the picture.

`length` changes the sound of the click: 0.1 ms is a pin, and 5 ms is a finger.

## hold
@setup noise.out > hold.in; clock.gate > hold.clock; hold.out > amount.in; amount.out > filter.mod; saw.out > filter.in; filter.low > gain.in; gain.out > audio_out.left
@set clock.beats=0.25 amount.amount=1500 filter.cutoff=1800 filter.resonance=0.8 saw.freq=55 gain.gain=0.3
Keeps the value that comes in, until the clock goes up again. With `noise` in, it is random steps, the sound of a computer that thinks in an old film. With an `lfo` in, it is a staircase. With `pitch` in, it is a robot that learns a new note on each beat.

On most synths it is called *sample and hold*.
@more samplehold

## amount
@setup notes.freq > saw.freq; saw.out > filter.in; notes.velocity > amount.in; amount.out > filter.mod; !voice filter.low
@set amount.amount=4000 filter.cutoff=200
How much something should change something else. It multiplies, that is all, but the knob goes from -10000 to 10000, so it is right for things in Hz. Below 0 it turns the movement around: an envelope that *closes* the filter.
