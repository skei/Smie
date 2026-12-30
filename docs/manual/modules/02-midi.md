# midi

This group is about keys, wheels and fingers. The most important is `notes`. Everything that comes *after* it, following the wires, is run once for each key that is down. You don't choose this anywhere, and there is no box to put it in: the wires decide it. `voices`, or `audio_out`, adds all the voices together again.

![](voices)

So put what belongs to each note between `notes` and `voices`: oscillators, envelopes, filters. Put what belongs to all of them after `voices`: echo, chorus, reverb. A reverb for each of 16 notes sounds the same as one for all of them, and costs 16 times as much.

How many voices there can be, and if the synth is poly, mono or legato, is a setting for the whole graph: click on an empty place in the graph, and look in the inspector.

**Compared with others.** In Reaktor every module has a switch for mono and poly, and in Pure Data polyphony is something you build yourself with `poly` and `clone`. SynthEdit is closest: it also finds out by itself where the voices begin and end. In Smie a voice ends when no module in it says that it is busy. The envelopes do, so a note lives as long as its release.

## notes
@setup notes.freq > saw.freq; !voice saw.out
@show notes envelope
The keys that are played. `freq` is the tone in Hz, with pitch bend already in it, `gate` is 1 as long as the key is down, and `velocity` is how hard it was hit, from 0 to 1. `pressure` and `timbre` are for keyboards that can feel more than that.

The setup in the picture is the smallest synth that behaves like a synth. The saw plays the tone, `envelope` decides how loud it is, and `multiply` puts the two together. Without the envelope the note never knows when it is over, and it clicks.

**Glide** is how long the tone takes from the last key to this one. It is heard best when the graph is set to *mono* or *legato*.

**Try this**

- `velocity` through an `amount` of 3000 and into `mod` on a filter: hit harder, and it is brighter. This is what makes a synth feel like an instrument.
- `pressure` to the `depth` of an `lfo`: vibrato from the finger.
- Two `notes` with different `glide`, one for each oscillator: they start apart, and meet.
- `freq` through `scale` to the cutoff of a filter, so the high notes are brighter, as on nearly all real instruments.
@more midi mpe poly

## voices
@setup notes.freq > saws.freq; notes.gate > envelope.gate; saws.left > vca:multiply.a; saws.right > vca2:multiply.a; envelope.out > vca.b; envelope.out > vca2.b; vca.out > voices.left; vca2.out > voices.right; voices.left_out > reverb.left; voices.right_out > reverb.right; reverb.left_out > audio_out.left; reverb.right_out > audio_out.right
Adds all the voices together. Everything after this module runs only once, and goes on when the notes have ended. So this is where an echo or a reverb should come.

If you forget it, nothing breaks: `audio_out` adds voices together too. But a reverb *before* it lives and dies with its note, so the tail is cut off when the envelope is finished.

**Good to know**

- `voices` doesn't make it softer when there are many notes. Eight keys are eight times as much sound. Turn it down with `gain`, or let a `limiter` or a gentle `drive` hold it together, as a real mixer would.
- Params can't be added together like this. If something after `voices` should follow the keys, use `last_note`, which there is only one of.

## last_note
@setup audio_in.left > tuned_delay.in; key:last_note.freq > tuned_delay.freq; tuned_delay.out > gain.in; gain.out > audio_out.left
@set tuned_delay.ring=0.9 gain.gain=0.3
The key that was hit last. There is only one of these, and not one for each note, so it is made for effects: a filter that follows the keyboard, a delay that is in tune, a robot voice. The picture shows a sound that rings with the key you hold, like singing into a piano.

`again` decides what happens when you hit a new key while the last one is still down. On, the gate closes for a moment, so an envelope begins again. Off, it stays open, and everything glides over.

**Good to know**

- In the DAW, an effect gets notes when you send them to it from another track. In Bitwig use a *Note Receiver*, or the note output of the track. In Reaper, put the midi on the same track as the effect.
- `freq` keeps its last value when all keys are up, so the effect doesn't jump.

See `examples/effects/tuned` and `examples/effects/robot`.

## touch
@setup notes.freq > saw.freq; notes.gate > envelope.gate; saw.out > vca:multiply.a; envelope.out > vca.b; vca.out > touch.left; touch.left_out > gain.in; gain.out > audio_out.left
@set gain.gain=0.3
What the finger does while the key is down. Press harder, and it gets louder and brighter. Slide up or down on the key, and it gets brighter or darker. Put it last in the voice.

On a keyboard that can't feel these things the sound goes through exactly as it was, so it costs nothing to have it there. That is the thought behind it: one module, and the instrument is ready for a Push, a Seaboard or a LinnStrument the day you meet one.

- `press` is how much louder it gets with all of the pressure. Half as much is added to the high part above 1200 Hz, because hard things sound brighter.
- `slide` counts from where the finger landed, and not from the middle of the key. So a note never begins in the wrong color.
- `more` is pressure from another place, like the mod wheel through `control`, for keyboards without pressure.
- `pressure` and `moved` come out again, smoothed, to use for anything else: the amount in an `fm`, the size in a `terrain`.

The container `expression` has this and vibrato on the mod wheel in one box.
@more mpe

## transpose
@setup notes.freq > one:saw.freq; notes.freq > transpose.freq; transpose.out > two:saw.freq; one.out > mix.a; two.out > mix.b; !voice mix.out
@set transpose.cents=9
A frequency, moved up or down. `semitones` are the steps on the keyboard, 12 is an octave, and `cents` are hundredths of them. Use one for each oscillator.

**Try this**

- 5 to 12 cents between two saws makes a fat and slowly moving sound. The two waves drift in and out of each other, and how fast depends on the note: this is called beating.
- 7 semitones is a fifth, and sounds strong with almost anything. -12 with a `triangle` or a `sine` puts a floor under the sound.
- `semitones` can have a wire, and it doesn't have to be a whole number. `exact` from `steps` through this is a melody, and an `lfo` with a depth of 0.2 is a vibrato that is as wide on all keys.
@more cent beating

## key_range
@setup notes.gate > kick:key_range.gate; kick.out > envelope.gate; sine.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set kick.low=36 kick.high=36 sine.freq=55 gain.gain=0.5 envelope.decay=0.2 envelope.sustain=0
Lets the gate through only for the keys from `low` to `high`. One for each drum, or two sounds on one keyboard with a split between them.

If there are four keys or fewer, the DAW shows the name of the module on them. So call it `kick` or `snare_key` in the graph, and Bitwig's drum view has the right names by itself.

**Good to know**

- Key 60 is the C in the middle, and drums begin at 36 on most pads.
- With one key for each drum, `freq` from `notes` isn't what you want. Give the oscillators a frequency of their own, as in the picture.

See `examples/instruments/drums`.

## key_up
@setup notes.gate > key_up.gate; key_up.speed > noise_level:multiply.a; noise.out > noise_level.b; noise_level.out > soft:gain.in; soft.out > audio_out.left; notes.freq > string.freq; notes.gate > string.gate; string.out > audio:gain.in; audio.out > audio_out.right
@set soft.gain=0.1 audio.gain=0.3
How fast the key was let go. It is 0 while the key is down, and then it is the speed, from 0 to 1, for the rest of the note. Not all keyboards can measure it, and those that can't send the same number each time.

Use it for the small noises when something stops: the damper that falls on a string, a key that knocks. Or for a release that is short when you jerk the finger away, and long when you lift it slowly.

## control
@setup audio_in.left > filter.in; control.out > scale.in; scale.out > filter.cutoff; filter.low > audio_out.left
@set scale.to_low=200 scale.to_high=8000
A wheel, a pedal or a knob on the keyboard. `number` says which one. Some that have a meaning everybody agrees on:

| number | what it usually is |
|---|---|
| 1 | the modulation wheel |
| 2 | breath |
| 7 | volume |
| 11 | expression, often a pedal |
| 64 | the sustain pedal. Smie already uses it to hold notes |
| 74 | brightness, and slide on mpe keyboards |

What comes out is 0 to 1, and already smoothed, because a midi controller only has 128 steps. `start` is what it is until somebody has moved it. This matters: a wheel that hasn't been touched yet has told no one where it is.

**Good to know**

- For most knobs on a keyboard you don't need this. A param with a knob on the plugin can be learned in the DAW, and in the standalone the eight knobs of a keyboard find the plugin's knobs by themselves. `control` is for what belongs to the instrument, like vibrato on the mod wheel.
@more midicc

## control_out
@setup lfo.out > scale.in; scale.out > control_out.value
@set lfo.rate=0.5 scale.from_low=-1
@kind notes
Moves a midi controller on something else, like another synth in the DAW. It is sent once at the start, and then only when it changes, so it doesn't fill up the midi track.

An `lfo` into controller 1 gives vibrato to any instrument that follows the mod wheel. A `follower` into controller 74 makes a synth brighter when the drums play. Use it in a graph for *Smie Notes*, or beside `note_out` in anything else.

## note_out
@setup notes.freq > note_out.freq; notes.gate > note_out.gate; notes.velocity > note_out.velocity
@set note_out.transpose=7
@kind notes
Plays a note on something else. With this Smie isn't only a synth, but also something that plays other synths: chords, arpeggios, melodies, generative music.

It begins a note when `gate` opens and ends it when the gate closes. Which note is decided by `freq`, if something is connected there, else by the key that is played, and else by `key`. `semitones` and `transpose` are added.

- **One note at a time** for each `note_out`. Three of them after `notes`, with different `transpose`, play a chord for each key.
- `follow` off: the note is chosen when the gate opens. On: there is a new note each time the tone has moved to another key.
- `exact` sends pitch bend for what is between the keys, so glide and vibrato from `notes` go out too. The instrument on the other side must have the same bend range: that is agreed by CLAP itself, but with plain midi set it to 48 semitones there.
- `pressure` and `timbre` go out for this note only.

**Good to know**

- If something is stopped in the middle, the note is ended for you. There are no hanging notes.
- In a note effect, midi that the graph doesn't use goes through by itself, see *Other midi* in the inspector.

See `examples/other/chords`.

## arp
@setup clock.gate > arp.clock; arp.freq > note_out.freq; arp.gate > note_out.gate; arp.velocity > note_out.velocity
@set clock.beats=0.25
@kind notes
Hold a chord, and it plays the keys one by one, a new one each time `clock` goes up. The rhythm isn't in the module: it is in what you connect to `clock`, so it can be `clock` for something steady, a row in `drum_grid` for a pattern, or `hits` for a drum loop that plays the chord.

`order` 4 is as you hit them, which is worth learning to use: the same chord is a different melody each time. `hold` goes on when the keys are up, until you hit new ones.

**Try this**

- Connect `freq` and `gate` to a `saw` and an `envelope` instead of `note_out`, and it is a synth with an arpeggiator built in.
- 2 octaves, `order` 5 and a clock of 0.125 through `reverb`: rain.
- Two of them, with `clock` at 0.25 and 0.375 beats. They meet every third step, and the pattern in between is longer than you would write yourself.

See `examples/other/arp`.
@more arpeggiator
