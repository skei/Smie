# Notes and voices

{^voices}{^notes}{^polyphony}An instrument is a graph with `notes` in it. This is the part of Smie that is most different from other modulars, and once you see it, it is very simple.

![](voices)

**Everything after `notes` runs once for each key you hold.** You draw *one* voice, and there are as many as you play. In the graph, these modules look like small stacks of cards. You don't have to think about which key goes to which oscillator.

**`voices` adds them together.** What comes after it exists only once. `audio_out` does the same, so in a small synth you don't need `voices` at all.

So where you put `voices` is a choice:

| before `voices` | after `voices` |
|---|---|
| oscillators, filters, envelopes: each note has its own | reverb, delay, chorus, compressor: all notes share one |
| distortion here is clean, even for chords | distortion here is dirty, because the notes disturb each other. Like a guitar amplifier |
| costs once for each note | costs once |

Something *outside* can go into the voices: one `lfo` for all the notes, one `knob`. If you connect *gate* from `notes` to the lfo instead, each note has its own, and they are no longer in step.

## How long a note lasts

{^envelope!and the voice}A note goes on until its envelopes are finished. Without any `envelope`, it stops when the key is up. When there are more notes than there is room for, the oldest one fades out quickly, in 5 ms.

If a sound is cut off too early, the usual reason is that there is no envelope that lasts as long as the sound. If notes never end, look for a `sustain` with a very long `release`.

Click the background of the graph, and the inspector has two settings for this:

- {^Voices, how many}**Voices** is how many notes there can be at the same time, 1 to 64. Fewer uses less memory, and less of the processor.
- {^mono}{^legato}**Plays**: *several notes*, *one note*, or *one note, legato*. With one note, the last key wins, and when you let it go, the sound goes back to a key that is still down. With legato, the envelopes don't start again as long as a key is held.

{^glide}`glide` in `notes` is how long the pitch takes from the last note to the new one. With legato it only glides when the keys overlap, like on an old mono synth.

## What notes tell

| | |
|---|---|
| `freq` | the pitch in Hz, with pitch bend and glide in it |
| `gate` | 1 while the key or the pedal is down, then 0 |
| `velocity` | how hard the key was hit |
| `pressure` | how hard it is pressed now |
| `timbre` | where on the key the finger is, on keyboards that can tell |

Other modules in the group [[Midi]]: `control` is a wheel or a knob on the keyboard, `key_up` tells how fast the key was let go, `touch` makes sense of fingers that press and slide, `key_range` only lets some keys through, and `last_note` is for effects: only one key, the last one, without any voices.

## The mod wheel and MPE

{^mod wheel}{^MPE}{^expression}The container `expression` does the usual things, so you don't have to build them each time.

- **Mod wheel is vibrato.** Put `expression` between `freq` on `notes`, and the modules that need the pitch. `wheel` is the same, 0 to 1, for something else, like how open a filter is.
- **Each finger, with MPE:** keyboards like Push 3, Seaboard and Osmose have bend, pressure and slide for each finger. The bend is in `freq` already. Put `left` and `right` on `expression` last in the voice, right before `voices`: pressing harder is louder and brighter, and sliding is brighter or darker, from where the finger was at first. On other keyboards nothing changes.

The instruments in the examples have both. `press` and `slide` are how much.

In a DAW, the DAW sends this for each note (turn on MPE for the keyboard there). When Smie runs by itself, it finds out when you play, or say `mpe = on` under `[sound]` in `settings.cfg`.

## Knobs that are different for each note

{^modulation!for each note}In Bitwig, and in other hosts that can do it with CLAP, a modulator can move a knob *for only one note*. This works for the knobs on everything before `voices`, and for a `knob` module that is only connected to such modules. Then each note can have its own filter sweep, from a modulator in the DAW. A knob after `voices`, like the volume, has one value for all.

## Notes out

{^midi out}`note_out` plays a note on something else: the instrument after it in the DAW, or whatever `midi_out` is connected to in JACK. After `notes`, there is one `note_out` for each note. `control_out` moves a controller there.

With these, Smie can make chords, arpeggios, humanizers, and sequencers for other synths. See `arp`, `sequencer`, `drum_grid`, and *harmony* in [[Things to build]].

## Names on the keys

{^key names}When a graph is made for a few keys, like drums, a DAW that can show names on the keys gets them: `key_range` called `kick_key` is *kick*. In Bitwig they are in the drum view of the clip editor. Only with CLAP.

## Effects with keys

{^effects!played with keys}An effect can listen to notes too: a filter that is tuned by the keys, a vocoder, a freeze button. Use `last_note` for one key at a time, or `notes` for all of them. In the DAW, send notes to the effect from another track. In Bitwig that is a *Note Receiver* before it, and in REAPER a send with only midi.
