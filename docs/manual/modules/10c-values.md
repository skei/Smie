## values_at
@setup bars.row > values_at.in; phasor.phase > values_at.move_x; values_at.out > scale.in; scale.out > filter.cutoff; audio_in.left > filter.in; filter.low > audio_out.left; filter.low > audio_out.right
@set phasor.freq=0.5 scale.to_low=200 scale.to_high=6000 values_at.way=2
One number out of all the ones in the wire. `x` is the place, from the left to the right, and `move_x` is added to it.

- After a `phasor`, with `way` on *around*, it is an lfo with the shape you drew. Several of them can read the same bars with different speeds.
- With a phasor as fast as a tone, the bars are a wave.
- `steps` gives exactly the numbers, and `line` goes softly between them.
- For a path, `out` is x and `second` is y. For a landscape, `y` and `move_y` choose the row.

## values_glide
@setup bars.row > values_glide.in; values_glide.out > overtones.loud; notes.freq > overtones.freq; !voice overtones.out
@set values_glide.up=600 values_glide.down=2000
The numbers come slowly to where they should be. Draw new bars in the setup, and hear one sound melt into another.

`up` and `down` are different times. Fast up and slow down makes peaks that sink, like the meters on an old mixer. It is good after `spectrum_values`.

## values_turn
@setup xy_pad.path > values_turn.in; lfo.out > values_turn.turn; values_turn.out > values_at.in; values_at.out > scale.in; scale.out > filter.cutoff; audio_in.left > filter.in; filter.low > audio_out.left; filter.low > audio_out.right
@set xy_pad.play=1 lfo.rate=0.1 scale.to_low=200 scale.to_high=5000
Moves all the numbers to the side. What falls out comes in again on the other side. With an lfo in `turn`, bars wander.

- `mirror` turns them around, so the last is the first.
- `bend` makes the middle ones larger or smaller, and leaves 0 and 1 where they are.
- `gain` and `add` are for how large they are.

Bars that wander into `overtones` are a sound that never stands still.

## values_mix
@setup one:bars.row > values_mix.a; two:bars.row > values_mix.b; lfo.out > offset:add.a; offset.out > values_mix.mix; values_mix.out > overtones.loud; notes.freq > overtones.freq; !voice overtones.out
@set lfo.rate=0.2 lfo.depth=0.5 offset.b=0.5
Two become one. With *mix*, 0 is `a`, 1 is `b`, and between them they melt together: two sounds, or two paths, as in `examples/instruments/paths`.

The other ways are *add*, *multiply* and *highest*. Multiply makes `b` a mask: only where it has something, there is something left of `a`. They don't need the same size.

## values_show
@setup curve_points.curve > values_show.in
Shows what is in a yellow wire: one row is bars, two are a path, and many are a landscape seen from above. The number under the mouse is in the corner.

For finding out what happens, and for the front.

## spectrum_values
@setup audio_in.left > to_spectrum.in; to_spectrum.out > spectrum_values.in; notes.freq > spectrum_values.freq; spectrum_values.out > overtones.loud; notes.freq > overtones.freq; !voice overtones.out
@set spectrum_values.places=1 spectrum_values.gain=6
How loud each part of a sound is, as a row of values.

- With `places` on *ear* they go from 40 to 16000 Hz, as we hear it. Good to look at, and to follow with `values_at`.
- With *overtones* the first is how loud it is at `freq`, the second at twice as much, and so on. Give `overtones` the same `freq`, and what you say into it is sung by the keys. In `examples/instruments/talk`, chords say words.

`tilt` makes the high ones louder, because most sounds have little there. `fall` is how slowly they sink: short for words, long for a cloud.

## wavelets_values
@setup audio_in.left > to_wavelets.in; to_wavelets.out > wavelets_values.in; noise.out > two:to_wavelets.in; two.out > wavelets_loud.in; wavelets_values.out > wavelets_loud.loud; wavelets_loud.out > from_wavelets.in; from_wavelets.out > audio_out.left; from_wavelets.out > audio_out.right
How loud each of the nine octaves in a sound is. It is like `spectrum_values`, but quicker, so it hears the hits in a drum loop. In the setup, noise gets the rhythm and the colors of what comes in.

## picture_values
@setup picture_plasma.out > picture_values.in; picture_values.out > overtones.loud; notes.freq > overtones.freq; !voice overtones.out
@set picture_values.rows=1
The light in a picture as heights. With `rows` at 1 it is a line across the picture, and `y` is where. In the setup the line decides the overtones, so the colors that flow by are what you hear.

With many rows it is a landscape, for `values_at` to walk around in.

## values_picture
@setup xy_pad.path > values_picture.in; values_picture.out > picture_echo.in; picture_echo.out > picture_land.look; notes.freq > picture_land.freq; !voice picture_land.left_out picture_land.right_out
Makes a picture of the numbers, for the pink wires: bars are stripes, a path is a glowing line, and a landscape is seen from above. `wide` is how wide the line is.

What you draw in `xy_pad` can so be a picture with echoes, or a landscape to play.
