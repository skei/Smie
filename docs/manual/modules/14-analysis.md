# analysis

Modules that listen. They turn a sound into a number: how loud, which note, how fast, or *now*. With them an effect can answer to what you play, and an instrument can be played by a drum, a voice or a fridge.

They are small ears, and not magic. A clean signal with one thing in it works well. A whole song works less well, and often in an interesting way.

## follower
@setup audio_in.left > follower.in; follower.out > filter.mod; audio_in.left > filter.in; filter.low > audio_out.left
@set follower.amount=4000 filter.cutoff=200 filter.resonance=0.6
How loud the sound is, as a wave. In the picture it opens a filter for the same sound: play harder, and it says *wah*. That is an auto-wah, or an envelope filter, if you come from the bass side.

- `attack` is how fast it goes up, and `release` how fast it goes down again.
- `amount` is there because loudness goes from 0 to 1, and cutoffs don't.

With `side_in`, one track moves another. With `scale` turned around, it goes down when the sound goes up: that is a compressor.
@more envelopefollower

## rms
@setup audio_in.left > rms.in; rms.out > meter.in; audio_in.left > audio_out.left
How loud the sound is on average, close to how we hear it. A `follower` sees a short peak that you hardly notice, and this one doesn't. Use this for things that should follow *how loud it feels*, and `follower` for things that should follow the drummer.
@more rmslink

## hits
@setup audio_in.left > hits.in; hits.gate > envelope.gate; sine.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set hits.low=20 hits.high=150 sine.freq=50 envelope.decay=0.2 envelope.sustain=0 gain.gain=0.8
Opens a gate each time something begins in the sound. So a drum loop can play something else: in the picture each kick is followed by a deep sine.

`low` and `high` choose what it listens to: 20 to 150 Hz is the kick, and above 6000 Hz the hihat. `level` is how hard it was hit.

- Finds too many? Turn down `sensitive`, or turn up `pause`.
- It is about 15 ms late, because it has to hear the beginning of something to know that it began.

See `examples/effects/follow`.
@more onset

## level_gate
@setup audio_in.left > level_gate.in; level_gate.gate > envelope.gate; noise.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left; audio_in.left > audio_out.right
@set level_gate.threshold=-20 envelope.attack=0.002 envelope.decay=0.15 envelope.sustain=0.2 gain.gain=0.3
A gate that is open while the sound is louder than the line. Drag the line in the picture. The sound has color where it is loud enough, so you see at once if the line is in the right place.

In the picture a drum in the left ear gets a splash of noise in the right moment. `over` is how much louder than the line it is, from 0 to 1, and is good for how hard something should be hit.

- `hold` is how long the gate stays open after the sound was loud enough. Too short, and it opens and closes many times in one tone.
- `hits` finds where something *begins*, also in a loud song. This one only looks at how loud it is, and is not late at all.
@more noisegate

## beat
@setup audio_in.left > beat.in; beat.gate > envelope.gate; noise.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.001 envelope.decay=0.03 envelope.sustain=0 envelope.release=0.03 gain.gain=0.2
Finds the beat in music that comes in, and how fast it is. For a sound that isn't in time with the song, like a live drummer or an old record. If it is in time, use `clock`, which *knows*.

It needs some seconds, and `sure` tells how much it believes in what it has found. In the pauses it goes on by itself.

`slowest` is the speed it chooses from: it finds one from this to twice as much. So for something at 140, 75 is right, and it won't say 70.

`time` is the length of a beat in seconds, for a `delay`. See `examples/effects/follow`.
@more beattracking

## pitch
@setup audio_in.left > pitch.in; pitch.freq > saw.freq; audio_in.left > follower.in; saw.out > multiply.a; follower.out > multiply.b; multiply.out > audio_out.left
@set follower.release=60
Finds the tone of a sound with one note at a time, in Hz. Sing into it, and the saw in the picture sings along.

- `lowest` and `highest` are where to look. Tell it what is true, and it makes fewer mistakes: 80 to 800 for most voices.
- `steady` is how long a leap must last before it is believed. Voices are full of short moments that look like another octave. For yodeling, turn it down.
- `sure` says how much of a tone there is at all. Use it to close a gate when somebody says *s*.

It compares the sound with itself a little earlier, a method called YIN.

See `examples/effects/shadow`.
@more yin
