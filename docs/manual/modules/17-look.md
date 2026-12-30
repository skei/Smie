# look

Modules that draw. They are for understanding what happens while you build, and for the front of the finished plugin. Most of them have an `out`, where the sound comes out as it went in, so they can be put on any wire.

They only work while the window is open, and they only draw. If you worry about the processor, `spectrum` and `waterfall` are the ones that cost something.

Every picture here is made by a `gfx:` section in the module, and you can open the module and see how. See [[Pictures and the mouse]].

## scope
@setup notes.freq > saw.freq; saw.out > filter.in; filter.low > scope.in; !voice scope.out
@set scope.time=15 filter.cutoff=1500 filter.resonance=0.8
@play 48
Shows the wave. It waits until the wave goes up through 0, so it stands still. `time` is how much of it you see, from left to right, and `zoom` makes it taller.

The best teacher there is. Put one after an oscillator, turn everything, and look.
@more oscilloscope

## spectrum
@setup audio_in.left > spectrum.in; spectrum.out > audio_out.left
Shows which frequencies there are, from 20 Hz to 20000 Hz. The top is 0 dB, and the bottom -90 dB. The bass is to the left, and each octave is as wide as the others, as on a piano.
@more spectrumanalyzer

## waterfall
@setup audio_in.left > waterfall.in; waterfall.out > audio_out.left
Which frequencies there are, as a landscape. The newest is in front, and it moves away. Drag it to look from another side. It is as useful as `spectrum`, and much better to have on a screen behind you when you play.
@more spectrogram

## chart
@setup notes.gate > envelope.gate; envelope.out > chart.in; notes.freq > saw.freq; saw.out > multiply.a; chart.out > multiply.b; multiply.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.2 envelope.decay=0.5 envelope.sustain=0.4 chart.time=2 gain.gain=0.3
A value that moves: draws where it has been. For envelopes, lfos and all the other things that are too slow for a `scope`. `low` and `high` are the bottom and the top.

After `notes` each note has its own, so it begins again with every key. `history` goes on.

## history
@setup lfo.out > history.in; lfo.out > scale.in; scale.out > sine.freq; sine.out > gain.in; gain.out > audio_out.left
@set lfo.rate=0.7 lfo.shape=0.5 history.low=-1 scale.from_low=-1 scale.to_low=200 scale.to_high=400 gain.gain=0.1
A value that moves, all the time. Like `chart`, but it goes on when a new note comes, and shows the note that was played last.

## show_value
@setup notes.freq > show_value.in; notes.freq > sine.freq; !voice sine.out
Shows a number: what a wire has right now, and the lowest and highest in the last seconds. When something doesn't work, this is the first thing to put on the wire. Often the number isn't what you thought.

## needle
@setup audio_in.left > needle.in; needle.out > audio_out.left
A meter with a needle, as on old mixers. It is as slow as they were, so it shows how loud something *sounds*, and not the peaks. The lamp is for those. `zero` is what 0 on the scale means.

It is also a good example of what the unit `gfx` can draw.
@more vumeter

## round_wave
@setup !fx stutter; stutter.left_out > round_wave.left; stutter.right_out > round_wave.right; stutter.cut > round_wave.mark
The last bars of the sound, around a circle, in time with the song. The hand shows where we are, and the beats are lines from the middle. A loop that is as long as the circle draws itself in the same place each time.

What is marked gets another color. In the picture it is what `stutter` has cut up. From sa_botage.

## plasma
@setup audio_in.left > plasma.in; plasma.out > audio_out.left
Colors that move with the sound. It has no use at all, and people will remember your plugin for it. Each pixel is calculated by the module itself, with `gfx_pixels`, so it is a good place to begin if you want to write something for the eyes.
@more plasmaeffect

## picture
@setup phasor.phase > picture.turn; sine.out > gain.in; gain.out > audio_out.left
@set phasor.freq=0.5 gain.gain=0
@hide sine gain phasor
Shows a picture from a file. It can be turned, made larger or smaller, and see-through, by wires or knobs. In the picture a slow `phasor` turns a record.

With frames it is a film: a file with all of them below each other, or beside each other. `count` is how many, and `film` goes from the first to the last. That is also how pictures of knobs are made.

## gallery
@setup gallery; sine.out > gain.in; gain.out > audio_out.left
@set gain.gain=0
@hide sine gain
Everything in the unit `gfx`, to look at and copy from. Click for the next page. Open its code beside it, and you have the whole drawing course.
