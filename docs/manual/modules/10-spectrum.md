# spectrum

A sound can be described as a wave, or as a list of how much there is of each frequency. Both say the same, and one can be turned into the other. In this group the wires carry the list: green ones, that can only be connected to each other.

![](spectrum)

`to_spectrum` turns a sound into a new list many times a second, the others change it, and `from_spectrum` makes sound of it again. However many there are between, it is only late once.

This is spectral processing, and it can do things that no filter can: a wall that lets through exactly one tone, a sound that is halfway between two others, frequencies that move, each by itself.

**Good to know**

- `to_spectrum` has a *Latency* in the inspector. 0.1 s gives fine frequencies, and 0.0125 s follows fast changes. You can't have both, and that isn't Smie's fault. It is the same law of nature as in quantum mechanics.
- All spectrums that meet must have the same latency.
- More things that work this way are found among the effects: `freeze`, `denoise`, `pitch_shift` and `vocoder`.
- If you want to write one yourself, the unit `fft` does the hard part, and `modules/spectrum_band.mod` is a good one to copy.

**Compared with others.** In Pure Data and Max this is done in a separate patch with `fft~`, and in most other modular programs it is only possible inside of a ready-made module. Here a spectrum is only another color of wire.

## to_spectrum
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_smear.in; spectrum_smear.out > from_spectrum.in; from_spectrum.out > audio_out.left
Splits a sound into frequencies, for the other modules here. Put one for each sound that comes in, and one `from_spectrum` where it should be heard again.
@more fftlink stft

## from_spectrum
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_shift.in; spectrum_shift.out > from_spectrum.in; from_spectrum.out > audio_out.left
Puts the frequencies together again. If nothing was changed on the way, the sound is the same as before, only later.
@more stft

## spectrum_band
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_band.in; spectrum_band.out > from_spectrum.in; from_spectrum.out > audio_out.left
@set spectrum_band.low=400 spectrum_band.high=1200
Only what is between `low` and `high` is left. An ordinary filter is a slope, and this is a wall. Turn on `inside`, and it takes away what is between them instead.

Several of these from the same `to_spectrum`, each into its own effect, is a vocoder, a multiband anything, or a puzzle.

## spectrum_shift
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_shift.in; spectrum_shift.out > from_spectrum.in; audio_in.left > mix.a; from_spectrum.out > mix.b; mix.out > audio_out.left
@set spectrum_shift.shift=80
Moves all frequencies just as many Hz. A tone with overtones at 100, 200 and 300 Hz becomes 180, 280 and 380. They don't fit together any more, and it is a bell.

Use `pitch_shift` to change the note. This changes the *material*.

A few Hz, mixed with the sound itself, is a slow and endless phaser.
@more frequencyshift

## spectrum_smear
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_smear.in; spectrum_smear.out > from_spectrum.in; from_spectrum.out > audio_out.left
@set spectrum_smear.time=5 spectrum_smear.mix=0.7
Each frequency dies away slowly, and by itself. Like a room without walls: no echoes, only the tones. It is the softest reverb there is, and on drums it is something else entirely.

Before `spectrum_shift` or after it are two different worlds. See `examples/effects/bells`.

## spectrum_morph
@setup audio_in.left > one:to_spectrum.in; side_in.left > two:to_spectrum.in; one.out > spectrum_morph.a; two.out > spectrum_morph.b; spectrum_morph.out > from_spectrum.in; from_spectrum.out > audio_out.left
From one sound to another, through what they have in common. At 0 it is only `a`, and at 1 only `b`. In the middle a frequency has to be in both to be loud. That is different from a mix, where you hear two sounds. Here you hear one, that is neither.

Works best when they share a key, or when one of them is noise.
@more morphing

## spectrum_pick
@setup audio_in.left > one:to_spectrum.in; side_in.left > two:to_spectrum.in; one.out > spectrum_pick.a; two.out > spectrum_pick.b; spectrum_pick.out > from_spectrum.in; from_spectrum.out > audio_out.left
@set spectrum_pick.kind=2
Two spectrums become one, by choosing for each frequency. *Louder* is a mix where nothing gets in the way of anything else, because only the strongest is heard in each place. *Softer* is what is left of both. *Without* takes what is in `b` out of `a`.

*Without* is the polite one: send the voice to `b`, and the pad steps aside exactly where the voice is, and nowhere else. A compressor with a sidechain turns all of it down.

## spectrum_tones
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_tones.in; spectrum_tones.tones > one:from_spectrum.in; spectrum_tones.rest > two:from_spectrum.in; one.out > audio_out.left; two.out > audio_out.right
Takes a sound apart in what sings and what doesn't. `tones` is what stays on the same frequency for a while, and `rest` is breath, hiss, bow and hits. Together they are exactly what came in, so anything you do to one of them is a change to only that half.

Echoes on the tones and not on the hits, or a drum loop without the ringing. `strict` is how clear a tone has to be, and a long latency in `to_spectrum` helps.

## spectrum_contrast
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_contrast.in; spectrum_contrast.out > from_spectrum.in; from_spectrum.out > audio_out.left
@set spectrum_contrast.contrast=2.5
As in a photo. With high `contrast` only the brightest is left: a few pure tones, and silence between them. 1 changes nothing. Below 1 everything that was hidden comes up, and at 0 all frequencies are just as loud, and it is a wall.

`blur` smears each frequency over the ones beside it, up to an octave. All of it together is as loud as before, whatever you do.

## spectrum_robot
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_robot.in; spectrum_robot.out > from_spectrum.in; from_spectrum.out > audio_out.left; last_note.freq > spectrum_robot.freq
Everything that comes in gets one pitch, and keeps only its color. Wire `freq` from `last_note` or `notes`, and a voice, a drum or a door sings what you play. `vocoder` does the same with a tone that you choose yourself, and this one has the tone inside.

If the old pitch shines through, put a `spectrum_contrast` before it, with `contrast` at 1 and some `blur`.

## spectrum_whisper
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_whisper.in; spectrum_whisper.out > from_spectrum.in; from_spectrum.out > audio_out.left
The frequencies are as strong as before, but nothing holds them together in time any more. A voice loses its pitch and becomes breath. With `from` only the top does.

The latency in `to_spectrum` decides what it is: 0.0125 s is a whisper that you can understand, and 0.1 s is a cloud.

## spectrum_slow
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_slow.in; spectrum_slow.out > from_spectrum.in; from_spectrum.out > audio_out.left
@set spectrum_slow.rise=0.3 spectrum_slow.fall=6
Each frequency can only get louder so fast, and softer so fast. A slow `rise` takes away the hits, and it is as if everything was played with a bow. With a slow `fall` the tones ring on by themselves, like strings that nobody stops.

`spectrum_smear` also lets things die away, but as mist. Here they are still tones.

## spectrum_paint
@setup audio_in.left > one:to_spectrum.in; audio_in.right > two:to_spectrum.in; one.out > spectrum_paint.left; two.out > spectrum_paint.right; beat_lfo.out > spectrum_paint.move; spectrum_paint.left_out > three:from_spectrum.in; spectrum_paint.right_out > four:from_spectrum.in; three.out > audio_out.left; four.out > audio_out.right
@set beat_lfo.beats=8
A filter that you paint with the mouse. Low is at the left, high at the right, and all the way down is off. The dashed line is 0 dB, and with *Shift* held you paint on the line again. The sound is behind it, as it is after the filter.

`move` slides the whole painting up and down, as many octaves as it says, and what goes out at one end comes in at the other. Paint some teeth, wire an `lfo` to it, and it is a phaser that no box of analog parts could make.

## spectrum_echo
@setup audio_in.left > one:to_spectrum.in; audio_in.right > two:to_spectrum.in; one.out > spectrum_echo.left; two.out > spectrum_echo.right; spectrum_echo.left_out > three:from_spectrum.in; spectrum_echo.right_out > four:from_spectrum.in; three.out > audio_out.left; four.out > audio_out.right
@set spectrum_echo.shift=30
Echoes where each frequency has its own time. The line is the time: the higher it is above a frequency, the later that frequency comes back. Click for a point, drag it, and drag the line between two of them to bend it.

With a line that goes up, a hit becomes a drop that falls the wrong way. With zigzag it falls apart in pieces, like rain on many roofs. `shift` moves each echo so many Hz from the one before it, so they climb, or sink. See `examples/effects/rain`.

## spectrum_tune
@setup audio_in.left > one:to_spectrum.in; audio_in.right > two:to_spectrum.in; one.out > spectrum_tune.left; two.out > spectrum_tune.right; spectrum_tune.left_out > three:from_spectrum.in; spectrum_tune.right_out > four:from_spectrum.in; three.out > audio_out.left; four.out > audio_out.right
Finds all the tones in the sound, and moves each of them to the closest note that is on. Click on the keys to choose the notes. The dots show how much there is of each. Choose a chord, and send in a train, a crowd or a drum loop: it sings that chord.

With `keys` on *played* it is the chord you hold on the keyboard, and the last one stays when you let go. `amount` in the middle is halfway in tune, and that is a sound too. Low sounds need 0.1 s latency in `to_spectrum`, or it can't tell the tones from each other. See `examples/effects/harp`, where the tones ring on afterwards.

## spectrum_pieces
@setup audio_in.left > one:to_spectrum.in; audio_in.right > two:to_spectrum.in; one.out > spectrum_pieces.left; two.out > spectrum_pieces.right; spectrum_pieces.left_out > three:from_spectrum.in; spectrum_pieces.right_out > four:from_spectrum.in; three.out > audio_out.left; four.out > audio_out.right
Cuts the sound in pieces, in time with the song, and does it for each octave by itself. Low is at the bottom, and time goes to the right. Click in a box for the next kind, and drag to give more of them the same:

- a small arrow to the right: the sound goes on as it is
- to the left: the last piece, backwards
- an arrow with a line before it: the last piece again. Several in a row play the same one again and again
- empty: silent

So the bass drum can go on while the cymbals are sucked backwards, or a voice can stand still in the top and go on below. `beats` is how long each piece is, and `steps` how many there are. *Shift* and drag cleans up, and a double-click on the numbers at the left gives you back the pattern it begins with. See `examples/effects/upside`.

## spectrum_swap
@setup audio_in.left > one:to_spectrum.in; audio_in.right > two:to_spectrum.in; one.out > spectrum_swap.left; two.out > spectrum_swap.right; spectrum_swap.left_out > three:from_spectrum.in; spectrum_swap.right_out > four:from_spectrum.in; three.out > audio_out.left; four.out > audio_out.right
The octaves in the sound change places. The lower row is what comes in, the upper one is where it goes, and each color is an octave. Drag one of them to another place, and the two swap. A double-click puts all of them back.

Each tone is moved by itself, so it is still a tone, only higher or lower. With `balance` each place is as loud as it was before. Without it, a bass that has moved to the top is far too loud there, and that can be fun too. `move` glides from the sound as it was to the swapped one: wire a slow `lfo` or an envelope to it.

Drums become other drums, and a voice becomes a crowd of small machines.

## to_wavelets
@setup audio_in.left > to_wavelets.in; to_wavelets.out > wavelets_loud.in; bars.row > wavelets_loud.loud; wavelets_loud.out > from_wavelets.in; from_wavelets.out > audio_out.left; from_wavelets.out > audio_out.right
@set bars.steps=9
Another way to split a sound: into octaves of small waves, *wavelets*. In a spectrum all tones are equally slow. Here the high octaves are quick and the low ones are slow, so a drum stays a drum when you change it.

The green-blue wire goes to the modules that are called `wavelets_`, and ends in `from_wavelets`. The latency is chosen here: 0.01 is square and sounds like an old computer, and the longer ones are rounder.

## from_wavelets
@setup audio_in.left > to_wavelets.in; to_wavelets.out > from_wavelets.in; from_wavelets.out > audio_out.left; from_wavelets.out > audio_out.right
Sound again. With nothing between the two, it is the same sound as before, only later.

## wavelets_loud
@setup audio_in.left > to_wavelets.in; to_wavelets.out > wavelets_loud.in; bars.row > values_turn.in; phasor.phase > values_turn.turn; values_turn.out > wavelets_loud.loud; wavelets_loud.out > from_wavelets.in; from_wavelets.out > audio_out.left; from_wavelets.out > audio_out.right
@set bars.steps=9 phasor.freq=1
How loud each octave is, from a yellow wire. With nine bars, each octave has its own, and the lowest is first. In the setup the bars go around, so the octaves take turns.

What comes from `wavelets_values` works too: then another sound decides.

## wavelets_move
@setup audio_in.left > to_wavelets.in; to_wavelets.out > wavelets_move.in; wavelets_move.out > from_wavelets.in; from_wavelets.out > audio_out.left; from_wavelets.out > audio_out.right
@set wavelets_move.again=0.4 wavelets_move.back=0.3
Sends the octaves up or down with `move`, and lets them stutter. `again` is the chance that an octave plays its last piece again, and `back` that it is played backwards, each by itself. `times` is how long the pieces are.

It is `wavelet_crush` in parts, for when you want something in between.

## wavelets_mix
@setup audio_in.left > one:to_wavelets.in; saw.out > quiet:gain.in; quiet.out > two:to_wavelets.in; one.out > wavelets_mix.a; two.out > wavelets_mix.b; wavelets_mix.out > from_wavelets.in; from_wavelets.out > audio_out.left; from_wavelets.out > audio_out.right
@set saw.freq=110 quiet.gain=0.3
Two sounds become one. *Strongest* takes the loudest of the two in each place, *shape* gives the shape of one to the other, and *mix* is an ordinary mix.

Both must have the same latency in `to_wavelets`. Else only `a` is heard.

## picture_filter
@setup audio_in.left > one:to_spectrum.in; audio_in.right > two:to_spectrum.in; one.out > picture_filter.left; two.out > picture_filter.right; picture_filter.left_out > three:from_spectrum.in; picture_filter.right_out > four:from_spectrum.in; three.out > audio_out.left; four.out > audio_out.right
@file picture_filter image window.png
A picture as a filter that moves. It goes from the left to the right, and what is light lets the sound through: high frequencies at the top, and low ones at the bottom. With `colors`, red is for the left side, blue for the right, and green for both. Choose your own .png or .jpg in the inspector, or with the right button on the front.

- `seconds` is how long it takes from one end to the other, and with `beats` it follows the song.
- `depth` is how much is taken away where it is dark. `dark` turns light and dark around.
- `turn` and `zoom` turn the picture and go closer. A line that lies down is a tone, and a line that stands up is a hit, so a picture with stripes goes from one to the other when it is turned.

It needs something with many frequencies: noise, drums, a full mix. See `examples/effects/window`.
