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
