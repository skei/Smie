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
- `move_x`, `move_y` and `grow` are for wires. Everything that goes out on one side comes in on the other.

**Try this**

- On an mpe keyboard: `timbre` to `move_x` and `pressure` to `grow`. You walk around in the landscape with a finger.
- Two lfos with different rates to `move_x` and `move_y`.

See `examples/instruments/terrain`. The idea of making it playable is from *Terrain* by Aaron Anderson, a free plugin worth a visit.
@more waveterrain terrainplugin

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
