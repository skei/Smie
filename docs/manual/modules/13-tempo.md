# tempo

Everything here follows the song. In the DAW it is the tempo and the place in the project, and in the program Smie it is the tempo and *Play* in the toolbar, or JACK.

**Beats.** All lengths are in beats, and one beat is a quarter note:

| beats | is |
|---|---|
| 4 | a bar, in 4/4 |
| 1 | a quarter note |
| 0.5 | an eighth |
| 0.25 | a sixteenth |
| 0.75 | a dotted eighth |
| 0.3333 | an eighth triplet |

**When the song stands still** most of these go on by themselves, so you can work without playing. The ones with `free` can be told not to.

They know *where* in the song they are, and not only how fast it is. So a pattern that is 16 steps long is at step 1 at each new bar, also when you begin to play in the middle.

## clock
@setup clock.gate > envelope.gate; noise.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set clock.beats=0.25 clock.swing=0.2 envelope.attack=0.001 envelope.decay=0.04 envelope.sustain=0 envelope.release=0.04 gain.gain=0.3
Opens a gate in time with the song. With `envelope` it is a rhythm, as in the picture, and with `steps` a melody.

- `length` is how much of the step the gate is open.
- `swing` makes every second step come later. 0.33 is a triplet feel.
- `phase` goes from 0 to 1 through the step. Put it into `shape_sine`, and the lfo is in time.
- `start` opens where the song begins. Use it for `reset`.

Two with 0.25 and 0.3333 beats, one in each ear, is a good start of a bad day.

## beat_time
@setup audio_in.left > mix.a; delay.out > gain.in; gain.out > mix.b; mix.out > delay.in; mix.out > audio_out.left; beat_time.time > delay.time
@set beat_time.beats=0.75 gain.gain=0.5
How long some beats take, in seconds. Connect it to the `time` of a `delay`, and the echo follows the song, also when the tempo changes. `tempo` is in beats per minute, for showing it, or for anything that should be faster when the song is.

## beat_lfo
@setup audio_in.left > filter.in; beat_lfo.out > filter.mod; filter.low > audio_out.left
@set beat_lfo.beats=2 beat_lfo.depth=1500 filter.cutoff=2000 filter.resonance=0.6
Slow waves in time with the song. Like `lfo`, but the speed is a length: `beats` 4 is once each bar, and 0.5 is a wobble on each eighth. `offset` begins later in the wave, 0.25 is a quarter of it.

An lfo that is 32 beats long is a movement that nobody notices, but everybody misses when it is gone.

## life
@setup life.gate3 > one:string.gate; life.gate5 > two:string.gate; life.gate7 > three:string.gate; one.out > mix.a; two.out > mix.b; three.out > mix.c; mix.out > gain.in; gain.out > audio_out.left
@set one.freq=110 two.freq=164.8 three.freq=220 gain.gain=0.5
Squares that live their own life. A square with two or three neighbors lives on. An empty one with exactly three comes to life. The others die, because they are lonely or because it is crowded. That is all of the rules, and it is called the Game of Life, by John Conway in 1970.

The squares are played from left to right, with one gate for each row, and they change each time around (`every`). Click to put new ones there while it plays. When everything has died, or only goes back and forth, it begins again from what you clicked last.

**Try this**

- Eight strings or bells in a scale: nothing sounds wrong, and it is never quite the same.
- `every` on 64: each generation is played four times, so you can hear what it is before it changes.
- `every` on 0: nothing changes, and it is an ordinary drum grid.
- Five squares like this, and they walk: one at the top in the middle, one to the right below it, and three in a row below that.
@more gameoflife

## sequencer
@setup sequencer.freq > saw.freq; sequencer.gate > envelope.gate; saw.out > filter.in; envelope.out > amount.in; amount.out > filter.mod; filter.low > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@like sequencer examples/other/groove.graph
@set sequencer.root=36 envelope.decay=0.2 envelope.sustain=0.1 envelope.release=0.1 filter.cutoff=200 filter.resonance=0.5 amount.amount=2000 gain.gain=0.3
A step sequencer to draw in. Drag in the large part for the notes, and click below it for on and off. A double-click on a note is the lowest.

What you draw is saved with the graph, and in the DAW with your project.

- `root` is the lowest note, and the picture is two octaves above it.
- `length` at 1 doesn't close the gate between the notes, so they flow into each other. With *legato* it is a real acid line.
- `pitch` is the note in semitones above the root, for transposing something else.
- `melody` is all of the notes at once, in a yellow wire.

If you write modules, this one is worth reading: it is an example of a picture you can click in, and of lists that are saved (`mouse:` and `values`).

See `examples/other/groove`.
@more stepsequencer

## drum_grid
@setup drum_grid.gate1 > kick:envelope.gate; body:sine.out > kick_vca:multiply.a; kick.out > kick_vca.b; drum_grid.gate2 > snare:envelope.gate; noise.out > snare_vca:multiply.a; snare.out > snare_vca.b; kick_vca.out > mix.a; snare_vca.out > quiet:gain.in; quiet.out > mix.b; mix.out > audio_out.left
@like drum_grid examples/other/groove.graph
@hide kick snare body quiet
@set body.freq=52 kick.decay=0.2 kick.sustain=0 snare.decay=0.1 snare.sustain=0 snare.release=0.1 quiet.gain=0.3
Eight rows with sixteen steps to click in, for drums. Drag to fill in more at a time. The lowest row is `gate1`.

It doesn't make any sound: each row is a gate, so what it plays is up to you. `sampler` with `whole` on, `skin`, an `envelope` and some `noise`, or things that aren't drums at all.

Fewer `steps` than 16 makes a pattern that walks against the bar. 12 steps is a waltz with itself.

See `examples/other/groove`.
@more drummachine

## lanes
@setup lanes.gate1 > gain.gain; audio_in.left > gain.in; lanes.gate2 > scale.in; scale.out > filter.cutoff; gain.out > filter.in; filter.low > audio_out.left
@blocks lanes 1:0:3:0.9 1:4:2:0.6 1:8:6:1 1:16:3:0.9 1:20:8:0.7 1:30:2:1 2:2:6:0.8 2:12:8:0.4 2:24:8:1 3:0:16:0.5
@set scale.to_low=300 scale.to_high=9000
Up to eight lanes with blocks that you draw, to turn anything on and off. It is the picture from `timeline`, with nothing behind it.

Inside a block the *gate* is open, as much as the block is high, and the *ramp* goes from 0 to 1 through it. So a gate is good for *how much*, and a ramp for something that should move on the way: a filter that opens, a pitch that falls.

In the picture lane 1 is the volume, and lane 2 is the filter.

There are eight patterns, and `chain` plays some of them after each other, as in `timeline`. *Random* fills the lanes with new blocks, a drag on it says how much, and the die beside a name does it for one lane.

**More than a sequencer**

- `follow` on *place*: the song no longer decides where in the picture we are, but the knob `place` does. So one knob goes through all of the blocks, and turns eight things on and off on the way. Draw a build-up from left to right, and play it with one hand. This is what `examples/effects/dictator` does.
- `keys`: each lane gets a key, from `first_key` and up, so you can play the effects like drums.
- `gates` and `ramps` say what comes out: how high the block is, or always 1, and a ramp that goes up, goes down, or stays.

## time_curve
@setup !fx time_curve
@like time_curve examples/effects/time.graph
Time itself, drawn as a curve. To the right is the time that goes, and down is how long ago what you hear is from. So a line at the top is *now*, and nothing happens. It is the idea of Gross Beat.

| a line that | is |
|---|---|
| falls slowly | slower, and lower, like a tape that is held back |
| falls as steep as time goes | standing still, so it is silent |
| rises | faster and higher, until it has caught up |
| falls twice as steep | backwards |
| jumps down, and stays there | something from earlier, once more |

Drag the points, bend the lines between them, and click for a new point. A double-click takes it away. Points land on the sixteenths, unless you hold shift. There are eight patterns: click on a number, or automate `pattern`, and the song has fills.

`back` is how long ago it is now, from 0 to 1. Send it to a filter, and the sound gets darker as it slows down.

See `examples/effects/time`.
@more glitch wowflutter

## stutter
@setup !fx stutter
@set stutter.chance=0.4
Repeats small pieces of the sound now and then, in time with the song. Drums love it. Each step has a `chance` to be cut up, into as many as `repeats` pieces, and some of them are played backwards or at another speed.

`pattern` is the important one. It is chance, but the *same* chance each time: pattern 7 always cuts up the same steps. So go through the numbers until one is good, and it stays good. Automate it, and the song has fills.

- `now` cuts it up as long as it is held. A button for the stage.
- `cut` is open while something is cut up. Wire it to a `chance_filter`, a `reverb` or a light.

Made after sa_botage. See `examples/effects/glitch` and `surprise`.
@more glitch

## chance_filter
@setup !fx chance_filter
@set chance_filter.chance=0.8
Now and then a filter, and another one each time. `low`, `high`, `band` and `fold` are how often each kind is chosen, and 0 is never. It moves up or down until the step is over, and the picture shows what comes.

As in `stutter`, the same `pattern` gives the same steps each time the song plays. Wire `cut` from a `stutter` to `on`, and only what is cut up is filtered. That is `examples/effects/surprise`.
@more glitch
