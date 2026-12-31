# filters

A filter makes some frequencies softer than others. Our ears are very interested in that, because it is how we tell an *a* from an *o*, and if somebody is behind a door.

Two of the pins are found on almost all of them. The param `cutoff` or `freq` is in Hz, and is for the knob. The signal `mod` is *added* to it, in Hz too, and is for envelopes and lfos. Put `amount` before it: an envelope only goes from 0 to 1, and a filter that opens 1 Hz isn't much to listen to.

**What to choose**

| you want | begin with |
|---|---|
| warm, round, a synth | `ladder` |
| clean, and low, band and high at once | `filter` |
| bass, middle and treble | `eq`, or `equalizer` to drag in |
| something that rings | `resonator`, `comb`, `tuned_delay` |
| something that talks | `vowel` |
| to split the sound and work on the parts | `bands` |

All of them stay stable however fast you move them, so an oscillator into `mod` is allowed, and a good idea.

## filter
@setup audio_in.left > filter.in; lfo.out > filter.mod; filter.low > audio_out.left
@set filter.cutoff=1500 filter.resonance=0.7 lfo.rate=0.3 lfo.depth=1200
A state variable filter, 12 dB per octave, with three outputs at the same time: `low` keeps the deep part, `high` the bright part, and `band` what is around the cutoff.

`resonance` makes it stronger right at the cutoff. Near 1 it almost whistles.

Drag the dot in the picture: sideways is the cutoff, and up is the resonance. Behind the curve is the sound as it comes out, and a weaker line shows where `mod` has moved the filter to. In a graph from before there was a picture, Shift+K shows it.

The strong line is `low`, and the weak ones are `band` and `high`.

**Try this**

- `low` and `high` added together is a notch. Take `low` from `high` with `subtract`, and it is something without a name.
- Two of them after each other is 24 dB per octave. Move their cutoffs apart, and there are two hills, like in a mouth.
- `freq` from `notes` to the cutoff, and `noise` in: the wind plays your melody.
@more svf vafilter

## ladder
@setup notes.freq > saw.freq; saw.out > ladder.in; notes.gate > env2:envelope.gate; env2.out > amount.in; amount.out > ladder.mod; !voice ladder.out
@set ladder.cutoff=200 ladder.resonance=0.7 ladder.drive=2 amount.amount=2500 env2.decay=0.4 env2.sustain=0.1
The warm one, 24 dB per octave, after the filter Robert Moog patented in the sixties: four small filters in a row, with a wire from the end back to the beginning.

- `resonance` near 1, and it whistles by itself. Then it is an oscillator, with `cutoff` as the pitch.
- `drive` is how hard it is pushed. The first step bends when it gets too much, and that is most of what people mean with *fat*.

In many of these the bass disappears when the resonance goes up. Here some of it is put back, on purpose.

The dot in the picture is the cutoff and the resonance.

The container `stereo_ladder` is two of them with the same knobs.
@more ladder vafilter

## eq
@setup audio_in.left > eq.in; eq.out > audio_out.left
@set eq.low=3 eq.mid=-4 eq.mid_freq=500 eq.high=4
Bass, middle and treble, 18 dB up or down. Small and cheap, so put one wherever something is in the way of something else. `mid_width` is in octaves: narrow to take something away, and wide to give something.

For something to look at while you turn, take `equalizer`.
@more eqcookbook

## equalizer
@setup !fx equalizer
@set equalizer.low_cut=40 equalizer.low=3 equalizer.body=-4 equalizer.bright=3 equalizer.high=2
An equalizer to drag in. Each dot is a part of the sound: sideways is where, and up is louder. Turn the wheel over one of the three in the middle to make it wider or narrower. The two at the sides take away everything outside of them. Behind the curve is the sound as it comes out.

**How to use one**, if you never quite have: pull a dot up a lot, move it slowly sideways until the sound is at its *worst*, and pull it down there. Then do nothing more, and turn the whole thing off and on to hear if it was a good idea.

See `examples/effects/equalizer`.
@more eqcookbook

## multi_filter
@setup !fx multi_filter; beat_lfo.out > multi_filter.mod
@set multi_filter.kind=1 multi_filter.cutoff=900 multi_filter.resonance=0.5 beat_lfo.depth=1.5
Seven filters in one, in a list to choose from: *low*, *steep-low*, *band*, *high*, *steep-high*, *notch* and *peak*. It glides from one to another, so you can change it while it plays, and even let the DAW do it.

- The steep ones take away twice as much: 24 dB for each octave, and not 12.
- `mod` is in octaves. 1 is twice the cutoff, and -1 is half of it, so an lfo with depth 2 is a good wah.
- The dot in the picture is the cutoff and the resonance. The weaker line is where `mod` has moved it.
- With `resonance` high, *peak* is a small bell that you can move around, and *notch* is what a phaser is made of.

See `examples/effects/sweep`.
@more svf

## band_levels
@setup !fx band_levels
@values band_levels bands 4
@values band_levels edges 0.25 0.5 0.8
@values band_levels level 2 -7 0 4
The sound in up to eight parts, from low to high, and how loud each of them is. Behind it is the sound itself: what comes in, and what goes out.

- Drag a line to the side, to move the border between two parts.
- Drag anywhere between two lines, up or down, for the level. All the way down is silence.
- A double-click in an empty place makes a new line there. On a line, it takes it away.
- **M** is mute, and **S** is solo: a quick way to hear what is where in a mix.

When nothing is changed, it sounds as if it wasn't there. `amount` is all the levels at once: 0 is nothing, and 2 is twice as much. The lines and the levels can't be automated by the DAW, but `amount` can.
@more linkwitz

## band_split
@setup audio_in.left > band_split.left; audio_in.right > band_split.right; band_split.left_1 > low:add.a; band_split.left_2 > drive.in; drive.out > low.b; low.out > sum:add.a; band_split.left_3 > sum.b; sum.out > audio_out.left
@set drive.drive=5
The same picture as `band_levels`, with an output for each part, so you can do something different with each. Up to four of them. Added together again, they are as loud as before.

**Try this**

- `drive` on the middle only, as in the picture. The bass stays clean, and the top doesn't get harsh.
- `width` 0 on the lowest part, and `chorus` on the next.
- Echoes only on the top. All of it is in `examples/effects/layers`.
@more linkwitz

## bands
@setup audio_in.left > bands.in; bands.low > mix.a; bands.middle > drive.in; drive.out > mix.b; bands.high > mix.c; mix.out > audio_out.left
@set drive.drive=6
Splits the sound in low, middle and high, to do something different with each. Added together again they are as loud as before, and that is harder than it sounds: these are Linkwitz-Riley filters, 24 dB per octave, the same as inside good loudspeakers.

In the picture only the middle is distorted, so the bass stays clean and the treble doesn't hiss. It is the secret behind most distortion on bass. A compressor on each band is a multiband compressor.

**Good to know**

- The parts are not moved in time, but they are turned in phase. If you mix them with the *untouched* sound, some frequencies disappear. Mix them with each other.
@more linkwitz

## notch
@setup audio_in.left > notch.in; notch.out > audio_out.left
@set notch.freq=50 notch.width=0.3
Takes away one frequency. The typical victim is hum, at 50 Hz in Europe and 60 in America. Add more of them at 100, 150 and so on, and an old amplifier is quiet.

Several of them that move, and it is a phaser with your own rules.
@more notchfilter

## allpass
@setup audio_in.left > ap1:allpass.in; lfo.out > scale.in; scale.out > ap1.freq; ap1.out > ap2:allpass.in; scale.out > ap2.freq; audio_in.left > mix.a; ap2.out > mix.b; mix.out > audio_out.left
@set lfo.rate=0.3 scale.from_low=-1 scale.to_low=200 scale.to_high=2000
Moves the parts of the sound a little in time, each frequency differently, but doesn't change how loud they are. Alone you hardly hear it. Mix it with the sound it came from, and some frequencies meet themselves upside down and disappear. That is a phaser, and the picture shows a small one.

Many after each other, in a loop, is the beginning of a reverb.
@more allpassfilter phaserlink

## comb
@setup noise.out > gain.in; notes.freq > comb.freq; notes.gate > envelope.gate; envelope.out > gain.gain; gain.out > comb.in; comb.out > quiet:gain.in; quiet.out > audio_out.left
@set comb.feedback=0.97 comb.damping=0.3 envelope.decay=0.05 envelope.sustain=0 envelope.release=2 quiet.gain=0.4
A very short echo, so short that it is heard as a tone. Its picture in a spectrum looks like a comb, with a tooth on each overtone, and that is where the name is from.

- `feedback` near 1 rings for a long time. Below 0 it sounds hollow, and an octave lower.
- `damping` takes the high part away each time around, so it dies away like a string does.

Any drum loop through this with the feedback at 0.95 is in tune with whatever you like.
@more combfilter

## resonator
@setup notes.gate > trigger.gate; trigger.out > amount.in; amount.out > resonator.in; notes.freq > resonator.freq; notes.gate > envelope.gate; resonator.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set resonator.ring=2 envelope.sustain=1 envelope.release=2 gain.gain=0.5 amount.amount=100
Rings when something hits it, at one frequency, for as long as `ring` says. Hit it with `trigger`, as in the picture, and it is a small bell. Put several beside each other, with tones that don't fit together, and it is a large one.

Put a voice or a drum loop into five of them, tuned to a chord, and the chord is heard whenever there is a reason.

**Good to know**

- A longer `ring` takes less from each sample, so a steady tone isn't louder, whatever the ring is. But one short click has very little in it. That is why there is an `amount` of 100 in the picture.
@more modalsynthesis resonance

## tuned_delay
@setup noise.out > burst:multiply.a; notes.gate > env2:envelope.gate; env2.out > burst.b; burst.out > tuned_delay.in; notes.freq > tuned_delay.freq; !voice tuned_delay.out
@set env2.decay=0.02 env2.sustain=0 tuned_delay.ring=0.8 envelope.sustain=1 envelope.release=1
A very short delay that whistles at a frequency. Send a short noise into it, as in the picture, and it is a string or a pipe.

It is a `comb` with a wild side, from sa_mael:

- `push` makes it stronger each time around, until it bites its own tail.
- `drum` turns some of it upside down, by chance. At 0.5 it is only noise with a color, a snare.

It can be in a loop, so two of them can feed each other. That is what `examples/instruments/mael` does.
@more karplus

## vowel
@setup audio_in.left > vowel.in; lfo.out > vowel.mod; vowel.out > audio_out.left
@set vowel.vowel=2 lfo.rate=0.7 lfo.depth=2
Makes any sound say something: 0 a, 1 e, 2 i, 3 o, 4 u. Inside there are three narrow filters, tuned to where a mouth has its hills. `size` below 1 is a larger head.

Best with something that has many overtones, like a saw, because it can only show what is there. For a mouth that you can drag in, see `vocal_tract`.
@more formant vowels

## octaves
@setup !fx octaves
@set octaves.sub=-12 octaves.middle=-20 octaves.air=6
Nine octaves of the sound, with the highest at the top, and a line in each to drag. To the right is louder, and all the way to the left is off.

It is made with wavelets, and not with ordinary filters. That is good for hits: the high octaves are quick, so a drum stays sharp, whatever you do.

- `clean` takes away what is softest, in all octaves. Turned up a little it takes away hiss, and turned up a lot only the skeleton is left.
- A longer *Latency* in the inspector keeps the octaves better apart. The shortest one, 0.01 s, sounds square, on purpose.

See `examples/effects/octaves`.
@more wavelets

## dc_blocker
@setup audio_in.left > fold.in; fold.out > dc_blocker.in; dc_blocker.out > gain.in; gain.out > audio_out.left
@set fold.amount=3 fold.offset=0.4 gain.gain=0.4
Takes away a sound that isn't centered around 0. You don't hear it, but it steals room, makes clicks when something starts and stops, and makes meters lie. Use it after `drive`, `fold` and `shaper` with an offset, and in loops, where small mistakes add up.
@more dcoffset
