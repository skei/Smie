# recipes

## subtractive
@setup notes.freq > saw.freq; notes.gate > envelope.gate; notes.gate > envelope2:envelope.gate; saw.out > ladder.in; envelope2.out > sweep:amount.in; sweep.out > ladder.mod; ladder.out > vca:multiply.a; envelope.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set ladder.cutoff=300 ladder.resonance=0.5 sweep.amount=3000 envelope2.attack=0.003 envelope2.decay=0.4 envelope2.sustain=0.1 envelope2.release=0.3 envelope.attack=0.003 envelope.decay=0.5 envelope.sustain=0.7 envelope.release=0.3 level.gain=0.3
The synth that most people have in mind when they hear the word. A `saw` has all the overtones, a `ladder` takes away the high ones, and an `envelope` opens the filter for a moment when you hit a key.

1. Begin with **New**, *New instrument*. You have `notes`, `saw`, `envelope` and a `multiply` that is the volume.
2. Put a `ladder` between the saw and the volume.
3. Add a second `envelope`, with `gate` from `notes`. This one is for the filter.
4. An envelope goes from 0 to 1, and a cutoff is hundreds of Hz. `amount` makes one into the other: 3000 means that the filter opens 3000 Hz when the envelope is at the top.

**What to turn first:** the `decay` of the filter's envelope, and the `resonance`. Between them are basses, plucks, brass and acid.

**Then:** use `saws` instead of `saw`, for a sound that is wide. Take `velocity` from `notes` into a `multiply` with the filter's envelope, and hard notes are brighter. Turn `glide` up on `notes`, and choose *one note, legato* in the inspector.

## bass
@setup notes.freq > saw.freq; notes.freq > sub_freq:transpose.freq; sub_freq.out > sub:sine.freq; saw.out > ladder.in; ladder.out > drive.in; drive.out > mix.a; sub.out > sub_level:gain.in; sub_level.out > mix.b; notes.gate > envelope.gate; envelope.out > sweep:amount.in; sweep.out > ladder.mod; mix.out > vca:multiply.a; envelope.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set sub_freq.semitones=-12 ladder.cutoff=120 ladder.resonance=0.3 sweep.amount=1500 drive.drive=4 sub_level.gain=0.8 envelope.attack=0.002 envelope.decay=0.25 envelope.sustain=0.6 envelope.release=0.1 level.gain=0.35
Two voices with different jobs. The `saw` goes through a filter and gets dirty, and the `sine` an octave below is never touched by any of it. That is why the bottom stays firm however much you turn `drive` up.

It is a trick for everything with much distortion: split the sound in a low and a high part, and only hurt the high one. `bands` can do the splitting when the sound isn't yours.

**Try:** `phase_bend` instead of the saw. `drive` *before* the filter instead of after it: the filter then takes away the harsh tones the drive made, and the bass is rounder.

## kick
@setup notes.gate > body_env:envelope.gate; notes.gate > drop:envelope.gate; drop.out > sweep:amount.in; sweep.out > sine.fm; sine.out > drive.in; drive.out > vca:multiply.a; body_env.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set sine.freq=48 drop.attack=0.001 drop.decay=0.05 drop.sustain=0 drop.release=0.05 sweep.amount=300 body_env.attack=0.001 body_env.decay=0.45 body_env.sustain=0 body_env.release=0.3 drive.drive=1.5 level.gain=0.6
Nearly every electronic kick drum is a sine that falls. It begins high and is down at 50 Hz after a few hundredths of a second, and the ear hears the fall as a *hit*.

- `drop` is the fall. 0.02 s is a click, 0.05 s is a kick, and 0.3 s is a tom, or a laser if `sweep` is 3000.
- `freq` on the sine is the tone you are left with. Tune it to the song.
- `drive` makes it heard on small speakers, because they can't play 50 Hz, but they can play the overtones.

`examples/instruments/drums` has this, and a snare and a hihat, each on its own key and with its own output.

## hihat
@setup notes.gate > envelope.gate; noise.out > filter.in; filter.high > vca:multiply.a; envelope.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set filter.cutoff=8000 filter.resonance=0.4 envelope.attack=0.001 envelope.decay=0.06 envelope.sustain=0 envelope.release=0.05 level.gain=0.6
Four modules: noise, without the low part, and short. With a decay of 0.4 s it is an open hihat. With `band` instead of `high`, around 1500 Hz, it is most of a snare: add a `sine` at 180 Hz.

Real hihats are metal, and have tones. Use a `cymbal` instead of the `noise` to hear the difference.

## electric_piano
@setup notes.freq > fm.freq; notes.gate > strike:envelope.gate; strike.out > fm.mod; notes.freq > tine_freq:transpose.freq; tine_freq.out > tine:sine.freq; notes.gate > tine_env:envelope.gate; tine.out > tine_vca:multiply.a; tine_env.out > tine_vca.b; tine_vca.out > tine_level:gain.in; fm.out > add.a; tine_level.out > add.b; add.out > vca:multiply.a; notes.gate > envelope.gate; envelope.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set fm.ratio=1 fm.amount=1.2 strike.attack=0.001 strike.decay=0.8 strike.sustain=0.2 strike.release=0.3 tine_freq.semitones=43 tine_env.attack=0.001 tine_env.decay=0.09 tine_env.sustain=0 tine_level.gain=0.12 envelope.attack=0.002 envelope.decay=2.5 envelope.sustain=0 envelope.release=0.25 level.gain=0.35
FM, as it was on every record in 1986. One `fm` is the body, and a very short and very high `sine` is the little hammer.

The secret is that the *amount* of FM falls faster than the *volume*. The note begins bright, and then it is nearly a sine. That is what almost everything does when it is hit: strings, bells, tables.

**Try:** `ratio` 3.5 for a bell, 14 for glass. Let `velocity` decide how much FM there is, and it feels like a piano. A `chorus` after `voices` is what the real ones had.

## wind
@setup pink_noise.out > filter.in; slow:random.out > sweep:scale.in; sweep.out > filter.cutoff; quick:random.out > gust:scale.in; filter.band > vca:multiply.a; gust.out > vca.b; vca.out > level:gain.in; level.out > pan.in; side:random.out > pan.mod; pan.left > audio_out.left; pan.right > audio_out.right
@set filter.resonance=0.85 slow.rate=0.4 slow.smooth=1 sweep.from_low=-1 sweep.to_low=250 sweep.to_high=1400 quick.rate=0.9 quick.smooth=1 gust.from_low=-1 gust.to_low=0.15 gust.to_high=1 side.rate=0.2 side.smooth=1 side.depth=0.6 level.gain=0.8
Nobody plays this one. Three `random`, each with its own speed, move the pitch, the loudness and the place, and it is never the same twice.

This is a small lesson about life in sounds: *one* thing that moves is an effect, and *three* that move independently of each other is weather.

**Try:** `resonator` instead of `filter`, and the wind has found a bottle. Much lower and with less `resonance`, it is the sea.

## dub_echo
@setup audio_in.left > mix.a; beat_time.time > delay.time; mix.out > delay.in; delay.out > filter.in; filter.band > drive.in; drive.out > again:gain.in; again.out > mix.b; mix.out > audio_out.left
@set beat_time.beats=0.75 filter.cutoff=900 filter.resonance=0.2 drive.drive=1.3 again.gain=0.65
An echo where each repetition has gone through a filter, and is a little more worn than the one before. You make it with a loop: `mix` goes to `delay`, and what comes out of the delay goes back to `mix`.

- `again` is how much comes back. Near 1 it goes on forever, and above it grows. Smie stops it before your ears are hurt, but sometimes that is just the sound you want: turn it up for a moment, and down again.
- `beat_time` follows the song. 0.75 is the dotted eighth that half of all reggae and all of U2 are made of.

**Try:** a `pitch_shift` in the loop, five semitones up, and each echo climbs. A `reverb` in it, and the echoes melt. Anything at all can be in there, and that is the reason to build your own echo.

## pump
@setup audio_in.left > left_vca:multiply.a; audio_in.right > right_vca:multiply.a; beat_lfo.out > scale.in; scale.out > curve.in; curve.out > left_vca.b; curve.out > right_vca.b; left_vca.out > audio_out.left; right_vca.out > audio_out.right
@set beat_lfo.beats=1 beat_lfo.shape=2 scale.from_low=-1 scale.to_low=0 scale.to_high=1 curve.curve=0.6
The breathing sound of a compressor that is pushed by the kick, without a kick, and without a compressor. A `beat_lfo` draws the same curve on every beat, in time with the song.

`shape` 2 is a ramp. If it goes the wrong way, swap `to_low` and `to_high` on `scale`: ranges can be turned around everywhere in Smie. `curve` is how it bends: more than 1 for a longer hole.

If you want the real thing, `examples/effects/duck` listens to the kick through the sidechain.

## auto_wah
@setup audio_in.left > follower.in; audio_in.left > filter.in; follower.out > filter.mod; filter.band > level:gain.in; level.out > audio_out.left
@set follower.attack=8 follower.release=120 follower.amount=2500 filter.cutoff=350 filter.resonance=0.75 level.gain=1.2
The louder you play, the more the filter opens. `follower` turns a sound into *how loud is it right now*, and that can move anything: a filter here, but also the amount of reverb, the speed of a phaser, or the pitch of another sound.

**Try:** a negative `amount` isn't possible on the follower, but put `scale` after it with `to_low` higher than `to_high`, and the wah goes down when you play harder. And send *another* sound into the follower, through `side_in`: now the drums play the guitar's pedal.

## split_drive
@setup audio_in.left > bands.in; bands.low > mix.a; bands.middle > drive.in; drive.out > mid_level:gain.in; mid_level.out > mix.b; bands.high > mix.c; mix.out > audio_out.left
@set bands.split1=180 bands.split2=3000 drive.drive=8 mid_level.gain=0.35
Distortion in the middle only. The bass keeps its weight, and the top doesn't get harsh. Mix engineers use this on everything, and it is five modules.

Whatever you have between `bands` and `mix` is a multiband something. Multiband `reverb` with nothing on the bass, multiband `width` with the low part in mono, multiband `crush` for the rest of us.

## self_playing
@setup clock.gate > string.gate; clock.start > pick:hold.clock; dice:random.out > pick.in; pick.out > notes_up:scale.in; notes_up.out > whole:round.in; whole.out > transpose.semitones; transpose.out > string.freq; string.out > soft:gain.in; soft.out > reverb.left; reverb.left_out > audio_out.left; reverb.right_out > audio_out.right
@set clock.beats=0.5 clock.swing=0.2 dice.rate=20 notes_up.from_low=-1 notes_up.to_low=0 notes_up.to_high=5 whole.step=1 transpose.freq=220 string.ring=5 string.bright=0.5 reverb.time=6 reverb.mix=0.4 soft.gain=0.5
A machine that makes music while you make coffee. The parts of it are worth knowing, because they are the parts of all such machines:

- `clock` says *when*. It follows the song.
- `random` says *what*, and `hold` keeps the answer until the next time the clock ticks.
- `scale` and `round` make it into whole semitones, from 0 to 5.
- `string` plays it.

All the notes of the chromatic scale are allowed here, so it is a bit strange. For a real scale, multiply with 2.4 after `round`, and an octave has five steps of the same size, nearly like in a gamelan. They fit together, whatever the dice say. Or let `steps` choose, or `arp` with a chord you hold.

**Try:** `modal` instead of `string`. A second machine with another `beats`, like 0.75. They meet every third beat, and now it is a piece.

## frozen_choir
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_smear.in; spectrum_smear.out > from_spectrum.in; from_spectrum.out > pitch_shift.in; pitch_shift.out > wet:gain.in; wet.out > mix.a; from_spectrum.out > mix.b; mix.out > chorus.left; chorus.left_out > audio_out.left; chorus.right_out > audio_out.right
@set spectrum_smear.time=8 spectrum_smear.mix=1 pitch_shift.shift=12 wet.gain=0.5 chorus.depth=0.6
Everything that goes in hangs in the air for eight seconds, without any beat or beginning left in it, and an octave above sings along. Play one chord. Wait. Play another one into it.

It is like a reverb, but a reverb has a room, and this has none. For even slower things, `stretch` and `paulstretch`.

## tiny_reverb
@setup audio_in.left > in_mix:mix.a; audio_in.right > in_mix.b; in_mix.out > quiet:gain.in; quiet.out > one_mix:add.a; one:delay.out > one_soft:one_pole.in; one_soft.low > one_gain:gain.in; one_gain.out > two_mix:add.a; quiet.out > two_mix.b; two_mix.out > two:delay.in; two.out > two_soft:one_pole.in; two_soft.low > two_gain:gain.in; two_gain.out > one_mix.b; one_mix.out > one.in; one.out > audio_out.left; two.out > audio_out.right
@set quiet.gain=0.3 one.time=0.0371 two.time=0.0533 one_gain.gain=0.8 two_gain.gain=0.8 one_soft.cutoff=5000 two_soft.cutoff=4000
How a reverb works, with nothing hidden: two delays that feed each other. The times have nothing in common, so the echoes never fall on top of each other, and the `one_pole` filters are the curtains in the room.

It rings like a small tiled bathroom. A real one has eight of these or more, and that is just what is inside `reverb`: open it with Enter, and see. If you want to make a reverb of your own, this is where to begin: add an `allpass` in front, let `lfo` move the times a little, or put `pitch_shift` in the loop.

## wheel_morph
@setup notes.freq > soft:sine.freq; notes.freq > hard:saw.freq; soft.out > blend.a; hard.out > blend.b; control.out > smooth.in; smooth.out > blend.blend; blend.out > vca:multiply.a; notes.gate > envelope.gate; envelope.out > vca.b; vca.out > level:gain.in; level.out > audio_out.left
@set control.number=1 smooth.time=60 level.gain=0.3
From one sound to another with the mod wheel. `control` is any wheel or knob on the keyboard, 1 is the mod wheel, and `smooth` takes away the steps, because midi only has 128 of them.

The same wheel can do several things at once: draw more wires from `smooth`, each through a `scale` of its own. That is what sound designers call a *macro*. When you use a `knob` instead of `control`, it is a knob on the plugin.

## harmony
@setup notes.freq > low:note_out.freq; notes.gate > low.gate; notes.velocity > low.velocity; notes.freq > third:note_out.freq; notes.gate > third.gate; notes.velocity > soft:multiply.a; soft.out > third.velocity; notes.freq > fifth:note_out.freq; notes.gate > fifth.gate; soft.out > fifth.velocity
@set third.transpose=4 fifth.transpose=7 soft.b=0.7
@kind notes
A note effect: one key becomes a major chord, on the instrument after it. It makes no sound itself.

Each `note_out` sends one note, `transpose` semitones away from the one you played. The two others are softer, because of the `multiply`, so your own note still leads.

In the DAW, put **Smie Notes** before an instrument on the same track, and make this in it. Or export it, and it becomes a small note plugin of its own.

**Try:** 3 instead of 4 for minor. Two `note_out` with `random` between `notes` and `velocity`, for a drummer who isn't a machine. Or `key_range` in front, so only the left hand plays chords.
