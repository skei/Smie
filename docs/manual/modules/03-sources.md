# sources

Where sound begins. All of them have `freq` in Hz, so they can be connected straight to `notes`, and most of them have `fm`, which is added to the frequency.

They are made to be clean: `saw`, `pulse`, `saws`, `triangle` and `morph` smooth out the jumps and corners in the wave (polyblep), and `wavetable`, `harmonics` and `fm` have other ways. Why that matters, and what else helps, is in [[When something goes wrong]] and in the group [[Building blocks]]. If you want to build a wave yourself from smaller parts, go to the group *phase*, and if you want something that behaves like a real instrument, to *physical*.

**What to choose**

| you want | begin with |
|---|---|
| the classic synth sound | `saw` or `pulse`, and a `ladder` |
| big and wide | `saws`, or `padsynth` |
| bells and electric pianos | `fm`, `modal` |
| plucked things | `string`, `string_pair` in *physical* |
| something that moves by itself | `wavetable`, `terrain` |
| somebody who talks | `phonemes`, or `vocal_tract` in *physical* |
| something wild | `lorenz` |
| your own recordings | `sampler`, `wavetable_file`, `paulstretch` |

## saw
@setup notes.freq > saw.freq; saw.out > filter.in; notes.gate > envelope.gate; envelope.out > amount.in; amount.out > filter.mod; filter.low > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set filter.cutoff=300 filter.resonance=0.4 amount.amount=4000 envelope.sustain=0.2 gain.gain=0.3
The wave that most synth sounds come from, because it has all the overtones: the second is half as loud as the first, the third a third, and so on. That gives a filter something to work with.

The picture is the whole recipe for what is called subtractive synthesis: a wave with too much in it, a filter that takes some away, and an envelope that moves both the filter and the loudness.

**Try this**

- Two saws with a `transpose` of 7 cents between them. It isn't a small difference.
- A `sine` with a few Hz into `fm` is a vibrato. The same sine with a few hundred Hz is a new and much rougher sound: that is the only difference between vibrato and frequency modulation.
@more sawtooth subtractive polyblep

## pulse
@setup notes.freq > pulse.freq; lfo.out > pulse.pwm; !voice pulse.out
@set lfo.rate=0.4 lfo.depth=0.3 
A square wave when `width` is 0.5. That one has only every second overtone, so it sounds hollow, like a clarinet or an old game. Make it narrower, and it becomes thin and nasal.

Moving the width all the time is called pulse width modulation, and sounds like two oscillators that aren't quite in tune. The picture does it with an `lfo` with a depth of 0.3. It is the string sound of half the synths from the seventies.

**Good to know**

- The wave is always centered around 0, whatever the width is, so moving it doesn't thump in the loudspeaker.
@more pwm square

## triangle
@setup notes.freq > triangle.freq; !voice triangle.out
Soft, and with a little more in it than a sine. Good an octave below something brighter, where it fills in the bottom without being heard as a sound of its own. And good into `fold`, which finds all kinds of things in it.
@more trianglewave

## sine
@setup notes.freq > sine.freq; mod:sine.out > amount.in; amount.out > sine.fm; notes.freq > mod.freq; !voice sine.out
@set amount.amount=300
Only one tone, and nothing above it. Alone it is almost nothing, but everything else can be made of it: that isn't poetry, it is what Joseph Fourier showed about two hundred years ago, and what makes the group *spectrum* possible.

Use it for the deepest bass, for the body of a kick drum, and as something that moves something else. In the picture one sine moves the frequency of another.
@more sinewave fourier

## saws
@setup notes.freq > saws.freq; !voice saws.left saws.right
Seven saws, spread out in pitch and between the ears. This is the sound of trance, and of any large synth pad since 1996, when Roland put it in the JP-8000 and called it a supersaw.

`detune` at 1 puts the outer ones a semitone away. Between 0.15 and 0.35 it is a big sound, and above that a crowd. `width` 0 is mono.

**Try this**

- `detune` from an envelope: begins as one, and becomes many. Or the other way around.
- Add a `triangle` an octave below, in the middle. The saws are so busy with each other that they don't have much bass left.
@more supersaw

## morph
@setup notes.freq > morph.freq; lfo.out > scale.in; scale.out > morph.shape; !voice morph.out
@set lfo.rate=0.2 scale.from_low=-1 scale.to_high=3
One wave that can be anything between saw (0), square (1), triangle (2) and sine (3). `shape` moves smoothly, so a wire to it is a movement in the tone that you can't get from a filter.

`pm` moves the wave instead of the frequency: 1 is once around. It is what most FM synths really do, and unlike `fm` it never makes the note go out of tune.

It comes from sa_mael, one of the plugins that Smie's toolkit was made for.

## fm
@setup notes.freq > fm.freq; notes.gate > bright:envelope.gate; bright.out > fm.mod; !voice fm.out
@set bright.decay=0.8 bright.sustain=0.1 fm.ratio=2 fm.amount=3
Two sines, where one bends the other. Three knobs give more different sounds than most filters do:

- `ratio` is how fast the second one is, compared to the first. Whole numbers fit with the note: 1 and 2 are like strings and organs, 3 is like a clarinet. Others don't: 1.4 and 3.5 are bells and metal.
- `amount` is how much, and that is how bright.
- `feedback` lets the second one bend itself, up to something close to a saw, and at last noise.

The envelope into `mod` is what makes it alive. Real things are brightest just when they are hit, and with FM that is one wire.

**Try this**

- Ratio 14, a small amount and a very fast decay: the metal in an electric piano. `examples/instruments/epiano` has two pairs of these.
- Let `velocity` decide the amount.
@more fmsynthesis chowning

## overtones
@setup notes.freq > overtones.freq; notes.gate > envelope.gate; overtones.out > multiply.a; envelope.out > multiply.b; multiply.out > gain.in; gain.out > audio_out.left
@set envelope.release=0.3 gain.gain=0.5
@hide envelope
Draw a sound. Each bar is one overtone: the first is the tone, the second is an octave up, the third an octave and a fifth, and the fourth two octaves. Drag across them to draw all of them in one go, and Shift takes them away.

**Shapes to know**

| bars | sounds like |
|---|---|
| only the first | a sine |
| falling evenly | bright and full, like a saw |
| only 1, 3, 5, 7 | hollow, like a clarinet (or turn `odd` to 0) |
| 1, 2, 4, 8, 16 | an organ |
| a hill around 5 to 8 | a nose, or a vowel |
| none of the first ones | thin, like glass |

`bright` makes each octave louder or softer than the one below, so an envelope there opens the sound like a filter does. `stretch` moves the overtones apart, first like a piano and then like a bell. There is never any aliasing, because the ones there isn't room for are left out.

`loud` takes the numbers from a yellow wire instead: bars that move, or what `spectrum_values` hears in another sound.
@more additive

## harmonics
@setup notes.freq > harmonics.freq; notes.gate > env2:envelope.gate; env2.out > scale.in; scale.out > harmonics.mod; !voice harmonics.out
@set harmonics.bright=0.1 scale.to_high=0.8 env2.decay=0.6 env2.sustain=0.2
A sine with all its overtones, where each one is a little softer than the one before. `bright` says how much softer. It goes from a pure sine to something like a saw, so it is a wave with the filter built in, and it never has any aliasing, because the overtones are counted before they are made.

`step` 2 takes only every second overtone, like a clarinet. 3 and up are hollow and glassy.

What is inside is a small piece of math from 1976, by James A. Moorer: the sum of thousands of sines, with only a few calls to `sin`.
@more dsf

## string
@setup notes.freq > string.freq; notes.gate > string.gate; notes.velocity > string.pluck; string.out > gain.in; notes.gate > envelope.gate; gain.out > vca:multiply.a; envelope.out > vca.b; vca.out > audio_out.left
@set envelope.sustain=1 envelope.release=0.4 string.ring=4 
A string that is plucked each time the gate opens. A short burst of noise goes round in a delay that is exactly as long as the wave should be, and each time around it loses a little of the high part. After a few rounds the noise is a string. It is one of the most beautiful tricks there is.

- `ring` is how long it is heard, and `bright` how much of the high part is left each time. Nylon is around 0.3, steel around 0.8.
- `in` puts your own sound into the string. A short `noise`, a drum, a voice: the string answers with what it has in common with it.

**Good to know**

- The note must live as long as the string. Without an envelope that says `voice_busy`, the note ends when you let go of the key, and the string is cut off. In the picture the envelope is there only for that.
@more karplus waveguide

## modal
@setup notes.freq > modal.freq; notes.gate > modal.gate; notes.velocity > modal.hit; notes.gate > envelope.gate; modal.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set envelope.release=3 envelope.sustain=1 modal.shape=1.8 gain.gain=0.5
Something that is hit: eight tones that ring, each with its own length. Physicists call them modes, and everything that can be hit has them. What makes a bell a bell is only where they are.

`shape` goes from a string (0), where the tones fit together, to a wooden or metal bar (1), to a church bell (2), and everything between them, which is where it gets interesting. `bright` is how loud and how long the high ones are: metal is bright, wood isn't.

**Try this**

- Shape 1, ring 0.3, bright 0.2 is a marimba. Shape 1, ring 6, bright 0.7 is a vibraphone.
- Put a sound into `in` instead of the gate, for example a drum loop. Everything it does hits the bell.
- An `lfo` on `shape`, slowly. The bell bends in your hands.
@more modalsynthesis bells

## noise
@setup noise.out > filter.in; lfo.out > scale.in; scale.out > filter.cutoff; filter.band > gain.in; gain.out > audio_out.left
@set lfo.rate=0.1 scale.from_low=-1 scale.to_low=300 scale.to_high=3000 filter.resonance=0.8 gain.gain=0.15
Every frequency, equally loud, and all by chance. Alone it is a waterfall. With a filter it is wind, and with a fast envelope it is a snare, a hat, a breath or a spark.

Into `hold` with a `clock` it is a sequence that nobody has written. As the first five milliseconds of nearly any sound it makes it more real, because real things begin with a noise.
@more whitenoise samplehold

## pink_noise
@setup pink_noise.out > gain.in; gain.out > audio_out.left
@set gain.gain=0.2
Softer than `noise`, because there is just as much sound in each octave, and not in each Hz. That is close to how we hear, and how much of nature sounds. Rain, wind, the sea.

It is also the best thing to listen to while you set an equalizer, since a flat curve sounds flat.
@more pinknoise

## scrub
@setup notes.gate > envelope.gate; notes.freq > scrub.freq; lfo.out > unit:scale.in; unit.out > scrub.move; scrub.left > vca:multiply.a; scrub.right > vca2:multiply.a; envelope.out > vca.b; envelope.out > vca2.b; vca.out > audio_out.left; vca2.out > audio_out.right
@file scrub sound bell.wav
@set envelope.attack=0.1 envelope.release=0.8 lfo.rate=0.1 unit.from_low=-1 unit.to_high=0.4 scrub.spray=0.02
Plays a sound file from a place that you choose, from 0 to 1. Not from the beginning: from *there*, for as long as you stay there. Drag in the picture, or send anything to `move`, and you walk through the sound, forwards, backwards, or standing still in the middle of a word.

- `kind` on *cloud* keeps the pitch, whatever the speed is. It is many small pieces, `size` long, spread out by `spray`.
- On *tape* it is the needle on a record. The speed of your hand is the pitch, and when you stop, it is silent.

**Try this**

- An `xy_pad` with a path that you draw. It is the example `examples/instruments/scrub`.
- A `phasor` that is slower than the file is long: the file is stretched. A little faster, and it is in time with your song.
- `random` to `move`, with a long voice recording. It is nonsense that sounds like it means something.
@more granular

## sampler
@setup notes.gate > sampler.gate; notes.freq > sampler.freq; notes.gate > envelope.gate; sampler.left > vca:multiply.a; sampler.right > vca2:multiply.a; envelope.out > vca.b; envelope.out > vca2.b; vca.out > audio_out.left; vca2.out > audio_out.right
@file sampler sound bell.wav
@set envelope.sustain=1 envelope.release=1 
Plays a sound file, higher and lower with the keys. Choose the file in the inspector, or right-click on the picture.

- `root` is the key where it sounds as in the file. Set it, and the sample is in tune.
- `start` is where it begins. A wire from `velocity` is a nice trick: hit softly, and the hard beginning is skipped.
- `loop` goes back to `loop_start` as long as the key is down. `whole` plays all of it, also when the key is let go, for drums.

**Good to know**

- Files can be .wav, .flac or .aiff, and are looked for in `sounds/` first. A graph remembers the *name* of a file there, and the whole path of one that is somewhere else. See [[What the DAW saves]].
- When you export, the sound itself goes into the plugin, so what you give away works alone.

See `examples/instruments/samples`.
@more sampling

## wavetable
@setup notes.freq > wavetable.freq; notes.gate > slow:envelope.gate; slow.out > wavetable.move; !voice wavetable.out
@set slow.attack=2 slow.decay=3 slow.sustain=0.3
Eight waves in a row, and `position` moves smoothly through them. `set` chooses the row: from soft to sharp, a wave that is started again and again, vowels, or fm. Between two sets is a mix.

The point is to *move*. A wave that stands still is only a wave, but one that wanders is an instrument. An envelope, an `lfo` or the mod wheel into `move`, or drag in the picture.

**Try this**

- Two of them, a few cents apart, with two lfos that don't have the same rate. It is never the same twice.
- Position from `random` with `smooth` at 1: a sound with a will of its own.

See `examples/instruments/waves`.
@more wavetablesynth

## wavetable_file
@setup notes.freq > wavetable_file.freq; lfo.out > wavetable_file.move; !voice wavetable_file.out
@file wavetable_file waves growl.wav
@set wavetable_file.position=0.5 lfo.rate=0.3 lfo.depth=0.4
The same, with waves from a file. It understands what most synths use, 2048 samples for each wave, so tables made for Serum, Vital and many others work, as .wav files. There are thousands of free ones.

Any other sound works too: it is cut into pieces of 2048 samples, whether it wants to or not. Speech is wonderful for this. At most 64 waves are used, spread evenly, if there are more.
@more wavetablesynth vital

## terrain
@setup notes.freq > terrain.freq; notes.gate > slow:envelope.gate; slow.out > scale.in; scale.out > terrain.grow; !voice terrain.left_out terrain.right_out
@set scale.to_high=0.3 slow.decay=1.2 slow.sustain=0.3 terrain.size=0.15
A landscape, seen from above, and a point that runs around in it, once for each wave. How high the ground is where it runs, is the sound. This has a name, wave terrain synthesis, and has been written about since the seventies, but few people have had it under their fingers.

Drag the loop to another place in the picture, and drag its edge to make it larger. Small loops on flat ground are soft, and large ones over steep cliffs are bright.

- `land` is which landscape: hills, rings in water, mountains, cliffs, and all the mixes between them.
- `narrow` turns the circle into a line, back and forth. `loops` makes an 8, or something with more crossings. `turn` turns it.
- `path` is for your own loop: draw one in `xy_pad`, and connect the yellow wire. `examples/instruments/paths` has two, that melt into each other.
- `move_x`, `move_y` and `grow` are for wires. Everything that goes out on one side comes in on the other.

**Try this**

- On an mpe keyboard: `timbre` to `move_x` and `pressure` to `grow`. You walk around in the landscape with a finger.
- Two lfos with different rates to `move_x` and `move_y`.

See `examples/instruments/terrain`. The idea of making it playable is from *Terrain* by Aaron Anderson, a free plugin worth a visit.
@more waveterrain terrainplugin

## plasma_land
@setup notes.freq > plasma_land.freq; notes.gate > slow:envelope.gate; slow.out > scale.in; scale.out > plasma_land.grow; !voice plasma_land.left_out plasma_land.right_out
@set scale.to_high=0.2 slow.decay=1.2 slow.sustain=0.3 plasma_land.speed=0.6
The same idea as in `terrain`, but this ground is never still. It is made of soft waves that move through each other, like the plasma in old demos, and all of it is calculated while it plays. So the sound moves too, and never quite repeats.

- `speed` is how fast the ground moves. At 0 it stands still, and then it is an ordinary, rather soft oscillator.
- `detail` is how much there is of the small waves, and `bend` lets the waves bend each other. Both make it brighter.
- The rest is as in `terrain`: drag the loop, or its edge, and `loops`, `narrow` and `turn` change its shape. With an `xy_pad` in `path`, it follows what you have drawn instead.

`picture_plasma` into `picture_land` looks almost the same. The pair is for changing the picture on the way, with an echo or a blur. This one is for when you only want the sound: it takes much less of the computer, and high notes are cleaner.

**Try this**

- A slow lfo to `move_x`, and `speed` at 0. Now it is you who move, and not the ground.

See `examples/instruments/lava`.
@more waveterrain

## picture_land
@setup notes.freq > picture_land.freq; notes.gate > slow:envelope.gate; slow.out > scale.in; scale.out > picture_land.grow; !voice picture_land.left_out picture_land.right_out
@file picture_land image coast.png
@set scale.to_high=0.2 slow.decay=1.2 slow.sustain=0.3 picture_land.soft=1
A picture is the landscape. What is light is high, what is dark is low, and a point runs around in it, once for each wave. Choose your own .png or .jpg in the inspector, or with the right button on the front. Without one there are some soft hills.

Soft pictures are soft sounds, and sharp edges are bright ones. A photo of a sky and a photo of a gravel road are two different instruments.

- `color` is what is high: all the light, or only what is red, green or blue. `red-blue` gives red to the left side and blue to the right.
- `soft` takes away the small details. Try it first if a photo is only noise.
- `slide_x` and `slide_y` let the picture move by itself, so many times across in a second.
- The rest is as in `terrain`, also `path`.

See `examples/instruments/relief`.

## picture_tones
@setup notes.freq > picture_tones.freq; notes.gate > picture_tones.start; !voice picture_tones.left_out picture_tones.right_out
@file picture_tones image drawing.png
@set picture_tones.octaves=4 picture_tones.seconds=6
Plays a picture as if it was notes. It is read from the left to the right. High up is a high tone, low down is a deep one, light is loud, and black is silent. Red is heard to the left, blue to the right, and green and white in the middle. The dots show which tones there are right now, and a click takes you to another place.

So you can draw music, in any program that draws. Thin lines on black are melodies, thick ones are chords, and dots are bells.

- `tune` is which tones there are. *Pentatonic* is always nice, *overtones* is one sound with a color that changes, and *free* has so many that lines glide.
- `seconds` is how long it takes, and with `beats` it follows the song instead.
- `clean` takes away what is almost black. Photos need a lot of it. `dark` turns it around, for drawings on white paper.
- `turn` and `zoom` turn the picture and go closer, also while it plays.
- `move` is for a wire. With an lfo there, the picture is played back and forth.

**Good to know**

- It is up to 96 sines at once, for each note. One voice is often enough.

**Compared with others.** This is an old and lovely idea: Iannis Xenakis had a machine for it, UPIC, in 1977, and MetaSynth has done it with colors since the nineties.

See `examples/instruments/drawing`.

## turning_dots
@setup turning_dots.left_out > audio_out.left; turning_dots.right_out > audio_out.right
@set turning_dots.blip=0.7
Dots in space that turn, and each of them is a tone. High up is a high tone, left is left, and the ones that are near are louder than those far away. Drag in the picture to turn it yourself.

- `blip` at 0 lets all of them sound, all the time. At 1 a dot is only heard just when it passes in front of you, so a turning ball becomes a music box.
- `shape` is how they are placed: a ball, a cube, a ring, a spiral, a wave or a cloud.
- `tilt` leans it towards you, and `roll` lets it go around the other way too. With both, it takes a long time before anything is repeated.
- `tune` and `octaves` are which tones there are. With *free* the dots glide, and that sounds like science fiction.

**Try this**

- A ring with `speed` at 0.5, `blip` at 1 and `tilt` at 0.2: a round that goes on and on.

See `examples/instruments/stars`.

## padsynth
@setup notes.freq > padsynth.freq; notes.gate > padsynth.gate; !voice padsynth.left padsynth.right
@set envelope.attack=0.8 envelope.release=2 envelope.sustain=1
Large, soft pads. In a synth each overtone is one tone. In a choir or a string section it is a small cloud, because nobody plays quite the same. This module makes the clouds directly, and that is why it sounds like many, without any chorus.

- `width` is how wide each cloud is. 5 cents is one instrument, 40 an orchestra, 200 a fog.
- `grow` is how much wider the high ones are. `even` turns down every second overtone, and makes it hollow. `bell` moves the overtones away from each other, until it is glass.

**Good to know**

- The original, by Paul Nasca, calculates a long wave first, and then plays it. This one calculates while it plays, so all the knobs can be turned, or have a wire.
- It has no beginning and no end. Give it an envelope with a slow attack.

See `examples/instruments/clouds`.
@more padsynth

## paulstretch
@setup notes.freq > paulstretch.freq; notes.gate > paulstretch.gate; !voice paulstretch.left paulstretch.right
@file paulstretch sound bell.wav
@set envelope.attack=1 envelope.release=3 envelope.sustain=1
Plays a sound file very, very slowly. Not a little slower, but 20, 100 or 10000 times, until only the color of it is left. A door that closes becomes a landscape, and a pop song becomes a cathedral.

`window` is how long each piece is. Short keeps some of the rhythm, and long makes everything soft. `move` is added to the place in the file, so an `lfo` can wander back and forth in it.

**Good to know**

- It is for one file. `stretch` does the same with sound that comes in.
- With the keys it is transposed too, so a stretched voice is a pad you can play chords with.

See `examples/instruments/slow`.
@more paulstretch granular

## phonemes
@setup notes.freq > phonemes.freq; wander:random.out > phonemes.pick; !voice phonemes.out
@set phonemes.phoneme=9 wander.rate=6 wander.depth=8
A small speech synth with 53 sounds, from *i* and *a* to *p*, *s* and *ng*. A buzz with the pitch of `freq`, or a hiss, goes through two filters, and the filters slide from one sound to the next. That slide is most of what makes it sound like a mouth.

The picture is a map of it: the first filter is up and down, and the second is left and right, so sounds that are close to each other in the mouth are close in the picture. The ones in another color are hisses. Click on one to choose it.

- `pick` is added to the number of the sound. Connect `random`, `steps` or a `sequencer`, and it talks.
- `speed` is how long a slide takes. 20 to 60 ms is somebody who talks, and 500 ms is somebody who yawns.
- `size` is the head. Over 1 it is a child, and under 1 a giant.
- `breath` at 1 is a whisper.

See `examples/instruments/babble`. `vocal_tract` is another way: it calculates the air in the throat itself.

## words
@setup last_note.freq > words.freq; last_note.gate > words.gate; words.out > audio_out.left
@set words.melody=0.3
A voice that says words, one for each note. The word in the picture is made of sounds, not letters, and you write it by clicking on them. `h a l ah uu` is *hello*, and `r ee p er` is *reaper*. You hear each sound when you click on it.

- The numbers at the top choose which of the eight words you see.
- A double-click on a sound in the word takes it away, and `<` takes the last one. `-` is a short pause.
- `word` is the first word it says, and `chain` is how many there are before it begins again. For one word all the time, turn `chain` to 1.
- `speed` is how quickly it talks, and `size` is the head: 1.2 is a woman, 1.35 a child, and 0.7 a giant.
- `melody` begins each word high and ends it low, as we do when we talk. At 0 it is a robot.
- `hold` stays on the last vowel until you let go of the key, for singing.

`talks` is open for as long as it says something. Use it to turn the music down while the voice is there.

It is easiest to understand at a low pitch, from 80 to 200 Hz. When it is hard to hear what it says, make the word longer with another vowel: `t ah i m` is easier to hear than `t ah m`.

For whole words, use it outside of voices, with `last_note`. In voices each voice has its own place in the list.

See `examples/instruments/hello`. `phonemes` is a simpler one, for sounds that aren't words.
@more formant speech

## lorenz
@setup lorenz.x > gain.in; gain.out > audio_out.left; lorenz.y > gain2:gain.in; gain2.out > audio_out.right
@set gain.gain=0.4 gain2.gain=0.4
A point that is thrown around between two centers, and never takes the same way twice. It is an old calculation of how air moves when it is warmed from below, and the picture is the famous butterfly.

Fast, it is a rough, deep tone that can't quite decide. With `speed` at 0.001 or so it is an lfo that nobody can predict, and `x`, `y` and `z` belong together without being the same. Connect them to three different things in a pad.

- With `rise` under 24 it falls to rest after a while. A small `push` wakes it up again.
- Put a drum in `push`, or another tone, and it is thrown out of its way each time.
