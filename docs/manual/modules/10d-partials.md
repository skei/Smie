## partials
@setup notes.freq > partials.freq; partials.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.spacing=0.5
@more additive
The beginning of the lilac wire: a tone and its overtones, as up to 512 sines. `count` is how many, and `tilt` how much softer each octave is. 0 is a buzz, 6 is like a saw, and with 12 and more it is soft.

`kind` says where the overtones would be in something else, and `spacing` goes there: 0 is an ordinary tone, 1 is all the way. Halfway is often the best.

- *string*, *bar*, *skin* and *bell* are how real things ring
- *wide*, *narrow* and *crowded* stretch them or push them together
- *moved* and *pairs* beat against each other, and *octaves* and *fifths* are like an organ
- *primes*, *golden*, *folded* and *random* don't exist anywhere else

`drift` lets each of them wander by itself. A few cents is alive, and more is seasick. With bars in `loud`, you draw how loud each overtone is, as in `overtones`.

## partials_sound
@setup notes.freq > partials.freq; partials.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.count=200 partials_sound.wide=1
Plays the list. It belongs at the end, and glides from one list to the next, so nothing clicks. Every second partial is to the left and the others to the right, as far as `wide` says, and the lowest stays in the middle.

With `start` on *together*, all sines begin at the same place, and the note begins with a sharp edge. *Spread* is softer. The more partials, the more it costs: 64 is little, and 512 with many notes can be felt.

## partials_filter
@setup notes.freq > partials.freq; partials.out > partials_filter.in; envelope.out > amount.in; amount.out > partials_filter.move; partials_filter.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.count=200 partials_filter.freq=300 partials_filter.slope=48 partials_filter.peak=12 amount.amount=4
A filter that only turns sines up and down. So it can be as steep as you like, and doesn't ring, whistle or get out of control. `peak` lifts the ones closest to `freq`, like resonance.

`move` counts in octaves, so an envelope of 0 to 1 through an `amount` of 4 opens it four octaves. With `follow` at 1, the filter is at the same overtone for all keys.

## partials_wave
@setup notes.freq > partials.freq; partials.out > partials_wave.in; partials_wave.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.count=128 partials_wave.speed=0.4 partials_wave.apart=1.5
Waves of loudness that roll through the partials. With `by` on *octaves* they are as wide all the way up, which is like a phaser, but cleaner. With *partials* they are close together at the top, and it glitters.

Turn `speed` below 0, and they roll down. At 0 they stand still, and `place` moves them: from an envelope, or a `beat_lfo` to follow the song. With `sharp`, only a few partials are heard at a time, and it sings.

## partials_ring
@setup notes.freq > partials.freq; partials.out > partials_ring.in; notes.gate > partials_ring.gate; partials_ring.out > partials_sound.in; partials_sound.left > voices.left; partials_sound.right > voices.right; !out voices.left_out voices.right_out
@set partials.kind=3 partials.spacing=1 partials.tilt=3 partials_ring.ring=4
Each partial rings by itself and dies away, the high ones first when `high` is up. With the gate connected it plucks them, and the note lasts until they are silent, so there is no envelope in the setup. Try the kinds in `partials`: this is a bar, and then a bell, a skin and a string are only one knob away.

Without a gate it is something else: whatever is loud for a moment, rings on. After `partials_steps` or `partials_drops` it is a reverb where nothing is late and nothing is muddy.

## partials_steps
@setup notes.freq > partials.freq; partials.out > partials_steps.in; partials_steps.out > partials_ring.in; partials_ring.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials_steps.order=2 partials_steps.many=12 partials_steps.length=0.3 partials.tilt=3 partials_ring.ring=1
Lights one partial for each step, in time with the song: an arpeggio inside a single tone. With an ordinary tone the melody is the row of overtones, the same as on a trumpet without valves. With another `kind` in `partials` it is a scale nobody has used.

`many` is how many it goes through, and `depth` how much is taken away from the others. See `examples/instruments/icicles`.

## partials_drops
@setup notes.freq > partials.freq; partials.out > partials_drops.in; partials_drops.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.kind=5 partials.spacing=0.6 partials_drops.often=15
Rain: partials light up by chance and fade. `often` is how many in a second. Few are drops, and hundreds are a shimmer.

- `low` brings more of them down to the low ones, and `reach` keeps them away from the top.
- `even` makes the high ones as loud as the low ones.
- `floor` is how much of the tone is heard between the drops.

## partials_blur
@setup notes.freq > partials.freq; partials.out > partials_blur.in; partials_blur.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials_blur.speed=80 partials_blur.amount=1
How loud each partial is, wanders. With a `speed` of 1 to 5 the tone is out of focus, and never the same twice. Around 50 and up, each sine becomes a small band of noise: breath, wind, a flute without the flute.

`from` and `until` leave the others alone, so only the top is breath. An envelope that falls fast into `amount` is the "ch" at the beginning of a note.

## partials_cloud
@setup notes.freq > partials.freq; partials.out > partials_cloud.in; partials_cloud.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials_cloud.voices=5 partials_cloud.apart=15 partials_sound.wide=1
Several of each partial, a little out of tune, so one becomes many. It is wider and smoother than a chorus, and it isn't late. `grow` makes the high ones more or less out of tune than the low ones.

There is room for 512 sines. 64 partials with 8 of each is all of it.

## partials_move
@setup notes.freq > partials.freq; partials.out > partials_move.in; lfo.out > partials_move.move; partials_move.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials_move.hz=40 lfo.rate=0.3 lfo.depth=0.5
Moves all of them. `semitones` is another note. `hz` is the same number of Hz for each of them, so they aren't overtones any more, and it is a bell, or a ring modulator without the sound you didn't want. `stretch` pulls them away from the lowest one, or towards it.

## partials_add
@setup notes.freq > partials.freq; partials.out > partials_move.in; partials.out > partials_add.a; partials_move.out > partials_add.b; partials_add.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials_move.semitones=7 partials_add.level=0.5
Two lists become one. In the setup the second one is moved a fifth up, so one key is two tones.

It is also how to split a tone and treat the parts differently: one half through `partials_wave`, the other through `partials_blur`, and together again before the filter. See `examples/instruments/smoke`.

## partials_follow
@setup audio_in.left > to_spectrum.in; to_spectrum.out > partials_follow.sound; notes.freq > partials.freq; partials.out > partials_follow.in; partials_follow.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.count=100 partials_follow.gain=6
@more vocoderlink additive
Each partial listens to a sound, at its own frequency, and becomes as loud as that. Talk into it and hold a chord, and the chord talks. It is a vocoder, but with a band for each overtone, always where the notes are.

- `shift` listens somewhere else: a large voice becomes a small one.
- `contrast` leaves only the loudest, or evens it out.
- A long `fall` makes a cloud of it, and `freeze` keeps a vowel for as long as you like.

It doesn't matter how loud the partials were before, so put filters and the others after this one. See `examples/effects/choir`.

## partials_loud
@setup curve_points.curve > partials_loud.loud; notes.freq > partials.freq; partials.out > partials_loud.in; partials_loud.out > partials_sound.in; !voice partials_sound.left partials_sound.right
@set partials.count=128
How loud they are, from a yellow wire: draw it with `curve_points` or `bars`, or let `values_turn` move what you have drawn. The middle is as it was, the top is `top` dB louder, and the bottom is silent.

With `by` on *ear* it is an equalizer, from 20 to 20000 Hz, and stays where it is when you play other notes. Three hills are a vowel. With *partials* it follows the keys.
