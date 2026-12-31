# effects

What is done to a sound after it is made. Most of them have `left` and `right`, and a few old friends (`drive`, `fold`, `crush`, `delay`, `phaser`) have only `in` and `out`, so use one for each side, or only one if the sound is in the middle.

**Put them after `voices`.** In an instrument an effect *before* `voices` is made once for each note. For a `drive` or a `fold` that can be exactly what you want: each note is distorted alone, and chords stay clear. For a reverb it is only expensive.

**In which order?** There are no rules, but this is where most people begin: gate, equalizer, compressor, drive, chorus or phaser, echo, reverb, limiter. Then swap two of them and listen.

**Pictures to drag in.** `compressor`, `gate`, `limiter`, `shaper`, `echoes`, `equalizer` and `timeline` are made to be used with the mouse, directly in the picture, in the graph and on the front of a plugin. A double-click takes one thing back to where it was.

**Late sound.** Some effects have to listen a little ahead, and what comes out of them is late. Smie counts it, tells the DAW, and the DAW moves the track so everything fits again. You see it on the pages of the modules in question. When you play live through them, you hear it.

## compressor
@setup !fx compressor
@set compressor.threshold=-24 compressor.gain=6
Turns down what is loud, so the rest can be louder. That is all there is to it, and entire careers are built on it.

Drag in the picture. The line on top of the sound is `threshold`: what is above it is turned down. The dots on the curve are `ratio`, how much, and `knee`, how gently it begins. Drag the sound itself up or down for how loud it comes out. The line that moves at the top is how much is taken away right now.

**Where to begin**

| for | threshold | ratio | attack | release |
|---|---|---|---|---|
| a voice that jumps up and down | where it takes away 3 to 6 dB | 3 | 0.005 s | 0.1 s |
| drums with more snap | the same | 4 | 0.03 s, so the hit gets through | 0.1 s |
| glue on a whole mix | 1 to 2 dB | 2 | 0.03 s | 0.3 s |
| pumping, on purpose | far down | 10 | 0.001 s | 0.2 s, in time with the song |

`listen_left` and `listen_right` let it listen to something else than what it turns down, see `side_in`.

See `examples/effects/compressor` and `examples/effects/duck`.
@more compressorlink compressordesign

## gate
@setup !fx gate
Lets the sound through only when it is loud enough. It takes away hum, headphones and breathing in the pauses.

Drag in the picture: the line is the threshold, and the shape beside it is how it opens and closes: `attack`, `hold`, `release`. `closed` is how loud it is when it is shut. -80 is silence, but -12 often sounds more natural, because total silence between words is spooky.

**Try this**

- Put a chord into it, and drums into `listen_left`. The chord plays the rhythm.
- A big `reverb` and then a gate with a long hold: the drum sound of the eighties, in two modules.
@more noisegate gatedreverb

## limiter
@setup !fx limiter
@set limiter.gain=8
Never louder than the limit, and it doesn't distort. It listens 2 ms ahead, so it can turn down *before* the peak comes.

Last in the chain, always. As a safety net, with `gain` at 0, it does nothing you can hear. With 3 to 6 dB of gain it makes things louder, and with 20 it makes them flat and tiring, though the first ten seconds are impressive.
@more limiterlink

## shaper
@setup !fx shaper
@set shaper.drive=16 shaper.top=0.7 shaper.bottom=0.5
Makes the sound dirtier by bending it, and you bend the curve. The two corners are how loud it can be, up and down, and pulling them sideways is how much it is pushed into them. The dot on the curve makes the corners round or sharp.

When up and down are the same, only odd overtones are added, and it sounds like a square: hollow and hard. When they are different, the even ones come too, and that is what people call tube sound.

**Good to know**

- Distortion makes overtones without an end, and the highest come back as aliasing. Put it in a container (*Ctrl+G*) and set oversampling to 4x in the inspector. It is the most useful reason to have containers.
@more waveshaper oversampling

## drive
@setup audio_in.left > drive.in; drive.out > gain.in; gain.out > audio_out.left
@set drive.drive=8 gain.gain=0.5
Presses the sound together with one line of math, tanh. At 1 to 3 it is warm, at 10 it is a guitar amplifier, and at 50 it is a square wave.

Before a filter it gives the filter more to work with, and after it, it rounds off the resonance. In a feedback loop it is a safety belt: nothing can ever get louder than 1.

The container `clean_drive` has it for both sides, with oversampling.
@more waveshaper

## fold
@setup notes.freq > sine.freq; sine.out > fold.in; notes.gate > env2:envelope.gate; env2.out > fold.mod; !voice fold.out
@set fold.amount=6 env2.decay=0.9 env2.sustain=0.1
When the wave gets too high, it isn't cut off, but folded down again. So the more you push, the more overtones there are, and they move all the time. This is the sound of the synths from the American west coast, from Don Buchla and after.

Put a *simple* wave into it, a sine or a triangle. A saw is already full, and becomes a mess. `offset` folds one side before the other, and is worth an lfo.

**Compared with** `drive`: drive goes towards a square, and stops there. This never stops.
@more wavefolding

## crush
@setup audio_in.left > crush.in; crush.out > audio_out.left
@set crush.bits=5 crush.rate=6000
Fewer steps up and down (`bits`), and fewer in time (`rate`). 8 bits and 11000 Hz is an old computer, 12 bits and 26000 is a sampler from 1987 that people pay a fortune for, and 3 bits is a fax machine.

There is no filter in it, so what is too high folds back. Usually Smie works hard to avoid that. Here it is the point.
@more bitcrusher aliasing

## delay
@setup audio_in.left > mix.a; delay.out > gain.in; gain.out > mix.b; mix.out > delay.in; mix.out > audio_out.left
@set delay.time=0.3 gain.gain=0.5
One echo, up to one second. To get more than one, make a loop: what comes out goes through a `gain` below 1 and in again, as in the picture. The module is made for that, so it needs no `delay1`.

It is more work than `echoes`, and more fun, because you can put anything in the loop. A filter, and the echoes get darker. A `pitch_shift`, and they climb. A `drive`, and they can go on for ever without exploding.

**Good to know**

- When `time` moves, the pitch moves, as on a tape. With a slow `lfo` of a few ms it is a chorus.
- `beat_time` gives a time that follows the song.

See `examples/effects/echo`.
@more delaylink

## delay1
@setup audio_in.left > soft:gain.in; soft.out > add.a; add.out > delay1.in; delay1.out > gain.in; gain.out > add.b; add.out > audio_out.left
@set gain.gain=0.9 soft.gain=0.1
One sample of delay. A graph that goes in a circle has no beginning, and something must be calculated first. This module says: use what was here one sample ago.

Smie puts one in for you when you draw a wire that makes a loop. The picture is one small loop, and it is a lowpass filter: with 0.9 in the gain, 90 % of the last sample is still here in the next one.

In Reaktor Core this is `z^-1`. In Pure Data the smallest loop is a whole block of 64 samples, so what is easy here is hard there.
@more digitalfilter

## echoes
@setup !fx echoes
Echoes to drag in, in time with the song. Sideways is the time, up is how loud: drag the first one, or the ones after it. They land on the sixteenths, unless you hold shift. Up is left, and down is right. Drag the line at the top down to take away the high tones, a little more for each echo.

0.75 beats, a dotted eighth, is the famous one. Play even eighths into it, and it fills in the spaces between them.

See `examples/effects/echoes`.
@more delaylink

## chorus
@setup !fx chorus
Makes the sound wide and moving, as if there were several of it. Inside, the sound is played six more times, three for each ear, each a few milliseconds late, and each moving a bit.

A `rate` of 0.3 and a `depth` of 0.5 is the pad everybody knows. A rate of 6 and little depth is an old organ. With `mix` at 1 the original is gone, and it is only wobble.
@more choruslink

## phaser
@setup audio_in.left > phaser.in; phaser.out > audio_out.left
@set phaser.feedback=0.7
Moves holes through the sound, slowly up and down. Six `allpass` in a row make three holes, and `feedback` makes the hills between them sharper. Below 0 the feedback is hollow instead.

It is best on something with much in it: `saws`, a guitar with drive, an electric piano. On a flute there is nothing to take away.
@more phaserlink

## reverb
@setup !fx reverb
@set reverb.time=4 reverb.mix=0.4
A room, from small to very large. Eight delays go round, each into all of the others, so one click soon is thousands.

- `size` is how far it is between the walls, and `time` how long until it is 60 dB softer. A small size with a long time is a metal pipe, and a large size with a short time is a hall full of coats.
- `damping` is how fast the high part disappears. More is softer walls.

**Good to know**

- In a synth, put it after `voices`.
- Take away the bass *before* it with a `one_pole` or an `eq`, and the whole mix gets clearer. Nobody misses it.

For a room that is calculated from its walls, see `room`. For a real one, `convolution`.
@more reverblink fdn

## room
@setup !fx room; lfo.out > room.move
@set lfo.rate=0.1 lfo.depth=0.3 room.mix=0.7
A room with walls that can move, and so can the sound in it. Each echo is as late as the way it goes, so when a wall comes closer, the echo from it gets higher, like a car on its way to you.

You stand in the middle. Drag the sound around in the picture. `width`, `depth` and `height` are in meters, so 2 x 2 x 2 is a shower, and 40 x 40 x 40 is an airship hangar.

- `move` moves all the walls: 1 is twice as large, and -1 is half. An `lfo` there makes the room breathe.
- `slow` is how heavy the walls are. At 0.005 s they can shake, and the room becomes an instrument.
- With `mix` at 1 the sound itself comes from its place in the room too.

See `examples/effects/walls`.
@more imagesource doppler

## convolution
@setup !fx convolution
@file convolution room hall.wav
@set convolution.mix=0.4
As in a real room, or through a real speaker. Somebody has made a very short sound in a church and recorded what came back. This module plays your sound through that recording, and it is as if you were there.

There are thousands of free recordings like that, called impulse responses, for churches, caves, springs, guitar amplifiers and oil tanks. Choose the file in the inspector. Up to five seconds, or half of that at 96000 Hz.

**Good to know**

- It is never late, which is rare for these.
- It works out by itself how loud it should be, so you can go from file to file without a shock.
- Any sound can be a room. A cymbal is a good one, and so is a word.

See `examples/effects/amp`, where it is both the speaker and the hall.
@more convolutionreverb openair

## convolution_move
@setup !fx convolution_move; lfo.out > scale.in; scale.out > convolution_move.to_other
@file convolution_move room hall.wav
@file convolution_move other bell.wav
@set lfo.rate=0.1 scale.from_low=-1
Like `convolution`, but the room can change all the time: larger, smaller, backwards, or on the way to another room. With a long file, turn `start`, and you walk through it.

`size` 2 is twice as large, and also an octave lower: that is what happens to rooms.

It is about 0.03 s late, and the change itself takes about a quarter of a second, spread out, so it doesn't click.

See `examples/effects/places`, a hall that turns into a bell.

## convolution_live
@setup audio_in.left > convolution_live.left; audio_in.right > convolution_live.right; side_in.left > convolution_live.room_left; side_in.right > convolution_live.room_right; convolution_live.left_out > audio_out.left; convolution_live.right_out > audio_out.right
One sound goes through another that is played now: drums through a voice, a voice through a chord. What they have in common is heard. The room is the last seconds of what comes in to `room_left` and `room_right`.

`hold` keeps the room as it is. So sing a tone, hold it, and play the drums through it.

**Good to know**

- Two sounds that have nothing in common give nearly nothing. Two that share a key give a lot.
@more convolutionlink

## band_compressor
@setup !fx band_compressor
@values band_compressor bands 4
@values band_compressor edges 0.25 0.5 0.8
@values band_compressor threshold -30 -24 -20 -26
A `compressor` for each part of the sound, from low to high. So a loud bass drum doesn't turn down the voice, which is what an ordinary one does.

Drag the lines to the side, and drag up and down between them for the threshold. The dim box is how loud that part is now, and what hangs from the top is how much is taken away. The wheel over a part makes it louder or quieter, and ctrl with a drag does too. A double-click makes a new part, or takes one away, and there is mute and solo.

- `down` is how much of what is above the threshold is taken away. 1 is all of it, and then it is a limiter.
- `up` makes what is *below* it louder. A little brings out all the small sounds, and a lot is the over-the-top sound of so much electronic music.
- `time` is all the attacks and releases at once. The low parts are slower than the high ones by themselves.
- `automatic` makes it about as loud as before, so you hear what it does, and not only that it is louder.

**Good to know:** solo one part at a time while you set it. And if everything moves all the time, turn `mix` down to a half.

See `examples/effects/multiband`.
@more compressorlink linkwitz

## buffer
@setup !fx buffer
The last beats of the sound, in a row of slices. Hold the mouse on one of them, and it is played again and again, in time with the song. Drag, and it is more of them. Let go, and the sound goes on where it would have been.

- `gate` does the same as the mouse, for a button, a key or a `sequencer`, with the slices you held the last time.
- `chance` jumps by itself, now and then, and `backwards` is how many of the jumps are played in reverse.
- `speed` 0.5 is an octave down, and half as fast.
- `hold` stops the recording. Then it is a small sampler.

Made after sa_botage. See `examples/effects/jump`. `stutter` does it by chance and with patterns, and `time_curve` with a drawing.
@more glitch

## grains
@setup !fx grains
@set grains.pitch=12 grains.spray=0.3 grains.density=6
Makes a cloud of small pieces of the sound you just played. Each is `size` long, 10 to 300 ms, and `density` is how many there are at the same time.

- `spray` spreads them out in time. At 0 it is almost an ordinary echo, and turned up it is a fog.
- `pitch` 12 or 7 above the sound itself is the sparkle that so much ambient music lives on.
- `freeze` keeps what is there now. Then turn `time` slowly, and you walk around in one moment.
@more granular

## stretch
@setup !fx stretch
@set stretch.stretch=10
Stretches what comes in, while it plays, until it is a cloud. It can't stretch time for real, so it gets later and later, and when it is `memory` seconds behind, it jumps to what is played now and begins again.

`hold` stops listening, and goes on with what it has. Play one chord, hold, and you have a pad to play over.

It uses a lot of memory, so never put it before `voices`.
@more paulstretch

## tape
@setup !fx tape
@set tape.wow=0.4 tape.flutter=0.3 tape.drive=2.5 tape.wear=0.5 tape.hiss=0.1
Like an old tape recorder. `wow` is slow wobbling, from a wheel that isn't quite round, `flutter` is fast wobbling, `drive` is how loud it is recorded, and `wear` is all the times it has been played before.

A little on a whole mix makes computers feel less like computers. A lot makes a piano sound like something you found in the attic.

It is 5 ms late, and the DAW makes up for it.
@more wowflutter tapesaturation

## pitch_shift
@setup audio_in.left > pitch_shift.in; audio_in.left > mix.a; pitch_shift.out > mix.b; mix.out > audio_out.left
@set pitch_shift.shift=7
Higher or lower, without changing how long it lasts. It finds the peaks among the frequencies, and moves each of them together with what belongs to it (a phase vocoder).

Best with one voice or instrument at a time. On drums the hits get soft. The *Latency* in the inspector is the choice between them: longer for deep and steady tones, shorter for drums and speech.

**Try this**

- 4 and 7 above, mixed in: a singer becomes a chord.
- In the loop of a `delay`, with 12: echoes that climb to heaven. Shimmer, it is called.
- A voice that is shifted sounds like a chipmunk, because the mouth is moved too. Put `voice_size` after it to put the mouth back.
@more phasevocoder

## freeze
@setup audio_in.left > freeze.in; freeze.out > audio_out.left
@show freeze
Holds the sound it hears when `freeze` is turned on, for as long as you like. Not a loop, but the spectrum itself, standing still, so there is no seam. `drift` makes it move a little, and less like a machine.

Connect `button` or a gate from `clock` to `freeze`, and it catches a moment now and then.
@more phasevocoder

## denoise
@setup audio_in.left > denoise.in; denoise.out > audio_out.left
@set denoise.threshold=-55
Makes what is softer than the threshold even softer, for each frequency by itself. So hiss disappears also *while* somebody speaks, which a `gate` can't do.

Turn up the threshold slowly while there is only noise, until it is gone, and stop there. Go far beyond that, and only the strongest tones are left, like a drawing of the sound. That is wrong, and beautiful.
@more spectralgating

## vocoder
@setup notes.freq > saws.freq; notes.gate > envelope.gate; saws.left > vca:multiply.a; envelope.out > vca.b; vca.out > voices.left; voices.left_out > vocoder.tone; side_in.left > vocoder.speech; vocoder.out > audio_out.left
@set envelope.sustain=1
Makes a tone talk: it gets the shape of the speech, but keeps its own pitch. `tone` should have many overtones, like `saws`, and `speech` can be anything that moves.

In the picture the voice comes in through the sidechain, and the keys play the tone: so this is an *instrument*, and you choose the voice as its sidechain in the DAW.

**Good to know**

- Low `detail` is softer and more like the old ones, high is easier to understand.
- An *s* needs noise in the tone. Mix in a little `noise` with the saws, or use `voice_shape`, which does it by itself.

See `examples/effects/robot`.
@more vocoderlink

## voice_shape
@setup audio_in.left > voice_shape.speech; key:last_note.freq > saws.freq; saws.left > voice_shape.tone; voice_shape.out > audio_out.left
Makes a tone talk or sing, like `vocoder`, but it hears what a throat does instead of splitting the sound in bands. It is what mobile phones do to your voice, and speaking toys did in 1978: linear prediction.

What you get for that is that *nothing is late*. You can sing through it on a stage. And it makes a hiss for the *s* and *t*, so the words can be heard.

- `size` is a smaller head (up) or a larger one (down).
- `hold` keeps the mouth as it is. Hold an *o*, and play the melody.

Together with `pitch`, which finds the note you sing, you have somebody that sings along: `examples/effects/shadow`.
@more lpclink vocoderlink

## voice_size
@setup audio_in.left > voice_size.in; voice_size.out > audio_out.left
@set voice_size.size=5
Makes the head of a singer smaller or larger, and the pitch stays: a child, a giant, or something between. `whisper` takes away the voice, and leaves the breath and the words.

2 or 3 semitones is enough to be somebody else. 6 is a cartoon. After `pitch_shift` it puts the mouth back: shift up 5, size down 5, and it is still you, only singing higher.

Nothing is late.
@more lpclink formant

## wavelet_crush
@setup !fx wavelet_crush
@set wavelet_crush.crush=0.5
Breaks the sound like a file with something wrong in it. It is split into octaves, and then each octave can be made of fewer steps, fall out, or play its last piece again, by chance.

- `move` sends the octaves up or down to where others should be. The rhythm is still there, but in the wrong drums.
- The shortest *Latency* in the inspector, 0.01 s, is square, like old computers.

See `examples/effects/broken`.
@more wavelets glitch

## wavelet_morph
@setup audio_in.left > wavelet_morph.a; saws.left > gain.in; gain.out > wavelet_morph.b; wavelet_morph.out > audio_out.left
@set wavelet_morph.keep=0.15 saws.freq=110 gain.gain=0.3
Two sounds become one. Both are split into small square pieces, and for each piece the strongest of the two wins. So a drum loop and a chord become a chord that is played by the drums, and it sounds like a file that is far too small.

- `morph` at 0 is only `a`, and at 1 only `b`. In the middle it is a fair fight.
- `keep` is how many of the pieces are left. With few of them you hear only the most important ones, and it gets rough and empty.
- `square` makes the pieces that are left in an octave equally loud.
- `how` on *shape* takes how loud each piece is from one sound, and which way it goes from the other. It is close to a vocoder with bad manners.
- With nothing in `b` and `morph` at 0, it is an effect for one sound.
- The shortest *Latency* in the inspector, 0.01 s, is square. The longer ones are rounder.

See `examples/effects/blocks`.
@more wavelets

## timeline
@setup !fx timeline
@like timeline examples/effects/timeline.graph
Messes up loops, in time with the song. There are ten effects in it, one for each lane, and you draw blocks where they should be on: Repeat, Reverse, Stop (like a tape), Half and Double (the speed), Crush, Gate, Filter, Echo and Reverb. The last two let single hits in, and ring on after the block.

- Drag in an empty place for a new block, its right end to make it longer, and the middle to move it. Up and down is how much, and the wheel too. A double-click takes it away.
- Click on a name to turn off a lane.
- There are eight patterns. Click on a number below the lanes, or drag it to another number to copy it. Automate `pattern`, or let `chain` play some of them after each other.
- *Random* fills all lanes that are on with new blocks. Drag on it to say how much. The die beside a name does it for one lane.
- With `keys`, each lane has a key on the keyboard, so you can play the effects.

`steps` and `beats` say how long the pattern is: 32 steps of 0.25 beats is two bars.

If you want other effects than these ten, `lanes` has the same picture, and gives you gates to use on anything.

See `examples/effects/timeline`.
@more glitch

## split_hits
@setup audio_in.left > split_hits.left; audio_in.right > split_hits.right; split_hits.left_hits > hits:mix.a; split_hits.left_rest > quiet:gain.in; quiet.out > hits.b; hits.out > audio_out.left; split_hits.right_hits > hits2:mix.a; split_hits.right_rest > quiet2:gain.in; quiet2.out > hits2.b; hits2.out > audio_out.right
@set quiet.gain=0.3 quiet2.gain=0.3
Splits a sound in two: the hits, like drums and fingers on strings, and the rest, like tones and rooms. Added together again, they are the sound as it was.

It listens in each octave for what is suddenly louder than it just was, and it doesn't care *how* loud. So it works the same on a soft passage and on a loud one, where a compressor or a gate would need a new threshold.

**Try this**

- The rest at 0.3, as in the picture: a loop gets dry and close. The other way around, and it is only the room.
- A `reverb` on the hits only. Or on the rest only, so the drums stay clear.
- `drive` on the rest: the drums stay clean, and the band is on fire.

`sense` is how little it takes to be a hit, and `length` about how long a hit is.

See `examples/effects/octaves`.
@more wavelets transient
