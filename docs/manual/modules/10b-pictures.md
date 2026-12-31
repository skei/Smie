## picture_plasma
@setup picture_plasma.out > picture_at.in; x:sine.out > picture_at.move_x; y:sine.out > picture_at.move_y; picture_at.light > gain.in; gain.out > audio_out.left; gain.out > audio_out.right
@set x.freq=110 y.freq=165 gain.gain=0.5
Makes a picture from nothing: soft colors that flow through each other, rings, rays or tiles. The edges always fit, so a loop in `picture_land` can go over them.

- `sharp` makes edges of the soft waves, and that is a brighter sound.
- `colors` is how many other colors there are. `picture_tones` and `picture_filter` hear red to the left and blue to the right, so it is also how wide the sound is.
- `push` makes it flow faster. Connect an envelope or `hits`, and it jumps with the drums.

See `examples/instruments/dream`.

## picture_tunnel
@setup picture_tunnel.out > picture_land.look; notes.freq > picture_land.freq; x:lfo.out > picture_tunnel.move_x; y:lfo.out > picture_tunnel.move_y; !voice picture_land.left_out picture_land.right_out
@set picture_tunnel.speed=0.15 x.rate=0.11 x.depth=0.2 y.rate=0.07 y.depth=0.2
A flight through a tunnel. The picture that comes in is on the walls, all the way around, and without one they are stones. In the demos from the nineties this was a table: for each point on the screen, how far away the wall is there, and which side of it you see. How far away it is, is 1 divided by how near the middle the point is, and that is the whole trick.

- `push` makes it jump ahead. Connect an envelope, a `follower` or `hits`, and it follows the drums.
- `twist` turns the walls more the further away they are, and `square` gives the tunnel corners.
- Drag in the picture to move the far end. With two slow lfos in `move_x` and `move_y` the tunnel bends.
- In `picture_land` the edges of the stones are bright tones. In `picture_filter` they are a filter that never stands still.

See `examples/effects/tunnel`.

## picture_voxel
@setup phasor.phase > picture_voxel.phase; picture_voxel.skyline > filter.in; picture_voxel.ground > scale.in; scale.out > filter.cutoff; !out filter.low
@set phasor.freq=110 scale.to_low=300 scale.to_high=6000 picture_voxel.high=0.7
A flight over a landscape, made as in the demos from the nineties: for each column in the picture it looks from the front and away, and draws only what sticks up behind the rest. Connect a picture, and what is light in it is high.

The edge between the mountains and the sky is also a wave. `phase` says where in it, from the left to the right and back again, and `skyline` is how high it is there. With a `phasor` it is a sound that changes as you fly: soft hills are soft, and sharp mountains are bright. More `high` and a lower `up` make it sharper. `ground` is how high the ground is under you, for a filter or anything else.

- Drag from side to side to turn, and up and down to fly higher or lower.
- For `skyline`, take the keys from `last_note` and not from `notes`. Then there is one landscape, and you fly also when no key is down. With `notes`, each voice would have a landscape of its own, and it stands still between the notes. For chords, send the picture to `picture_land` in the voices.
- With a slow lfo in `phase` the skyline is a slow and uneven movement, and not a sound.

See `examples/instruments/flight`.

## raytracer
@setup raytracer.out > picture_land.look; notes.freq > picture_land.freq; clock.gate > bounce:envelope.gate; bounce.out > raytracer.jump; !voice picture_land.left_out picture_land.right_out
@set raytracer.speed=0.12 clock.beats=1 bounce.attack=0.03 bounce.sustain=0 picture_land.size=0.35 picture_land.soft=0.5
Three shiny balls go around above a floor, with shadows, and mirrored in each other. For each point in the picture a ray of light is followed from your eye until it meets something, and then on from there. That is called ray tracing. It began as a script for Reaper in 2009.

- Drag in the picture to walk around the balls, and to look from higher up. The wheel takes you closer.
- `jump` lifts the balls, and `grow` makes them larger. A `clock` with an envelope makes them jump in time, and `hits` makes them jump with the drums.
- Turn `mirror` and `sky` down for a dark picture with three clear shapes, and `mirror` up for a lot of small details. In `picture_tones` that is a few tones, or very many.
- `paint` is for a softer picture: only some of it is painted each time, in dabs that lie over the old ones, so what moves leaves a trail. The idea is from Justin Frankel's cartoony version of the old script.

The picture on the wire is only made when something is connected to `out`. It is 15 new pictures each second, and costs a little over 1% of a core. See `examples/instruments/orbit`.

## picture_metaballs
@setup phasor.phase > picture_metaballs.phase; picture_metaballs.ring > filter.in; picture_metaballs.apart > scale.in; scale.out > filter.cutoff; !out filter.low
@set phasor.freq=110 scale.to_low=300 scale.to_high=6000
Soft balls that float around, and melt together when they meet. As in the demos from the nineties, the room is cut into small cubes, and for each cube the module finds out which corners are inside the balls. That gives the triangles of the surface (it is called marching cubes). Connect a picture, and it is what you see in the balls, as in a mirror.

The balls are a sound too. `phase` goes around the middle, and `ring` is how near the balls are on the way: a ball far away is a soft bump, and one that comes near is a sharp and bright one. `ring_side` is the same seen from the side, so the two together are stereo. High notes have no wrong tones in them, however near a ball comes.

- `melt` is how far away they feel each other. `size` and `spread` say how often they meet.
- `touch` opens a gate each time two of them melt together, for a drum, a bell or an envelope. `apart` is how far from each other they are, for a filter.
- `cubes` is how small the cubes are, and `flat` shows the triangles. With 8 cubes and `flat` at 1 it looks as it did when computers were slow.
- `grow` makes them larger, for a beat or an envelope. Then they run into each other, and there are more touches.
- Drag to turn them, and use the wheel to change the size. For `ring`, take the keys from `last_note`, as with `picture_voxel`.

See `examples/instruments/blobs`.

## picture_file
@setup picture_file.out > picture_tones.look; picture_tones.left_out > audio_out.left; picture_tones.right_out > audio_out.right
@file picture_file image coast.png
@set picture_file.spin=0.05 picture_tones.clean=0.4
A picture of your own on a wire, a .png or .jpg. It can slide, turn and come closer by itself, or with an lfo. Drag in it to move it, and use the wheel to come closer. A double-click puts it back.

Everything that comes after it is 128 x 128 points, so small details are gone. For one picture that stands still, choose the file in the module that plays it.

## picture_draw
@setup audio_in.left > picture_draw.left; audio_in.right > picture_draw.right; picture_draw.out > picture_echo.in; audio_in.left > audio_out.left; audio_in.right > audio_out.right
The sound draws. With *figure*, left moves the pen from side to side, and right moves it up and down, like on an old oscilloscope: the same sound in both is a straight line, and a wide sound is a cloud. *Wave* goes from the left to the right, and *circle* is the wave around a ring.

- `freq` is how many times the pen goes across or around. Give it the frequency of the note, and the picture stands still.
- `fade` is how long the light is there.

See `examples/effects/mirror`.
@more oscilloscope

## picture_mix
@setup picture_plasma.out > picture_mix.a; picture_file.out > picture_mix.b; picture_mix.out > picture_land.look; notes.freq > picture_land.freq; !voice picture_land.left_out picture_land.right_out
@file picture_file image coast.png
@set picture_mix.kind=2 picture_mix.mix=1
Two pictures become one. *Mix* goes from one to the other. *Multiply* shows the first where the second is light, *add* and *screen* put the light together, and *difference* makes new colors where they meet. `move` can be an envelope, so each note opens another picture.

## picture_echo
@setup audio_in.left > picture_draw.left; audio_in.right > picture_draw.right; picture_draw.out > picture_echo.in; picture_echo.out > picture_follow.in; audio_in.left > audio_out.left; audio_in.right > audio_out.right
@set picture_echo.zoom=1.06 picture_echo.spin=0.02
The picture comes back, a little larger, turned and in another color, and then once more. It is what happens when a camera films the screen it is shown on. A dot becomes a tunnel, and a line becomes a flower.

- Small numbers are enough: `zoom` from 0.95 to 1.08, and `spin` below 0.05.
- `much` at 1 never forgets. Something lighter has to come and cover it.
- Click in the picture to say where it comes from.
- `grow` and `turn_more` are for wires. A little of a `follower` in `grow`, and the tunnel jumps with the drums.
@more feedbackvideo

See `examples/effects/mirror` and `examples/instruments/dream`.

## picture_blur
@setup picture_file.out > picture_blur.in; picture_blur.out > picture_land.look; notes.freq > picture_land.freq; !voice picture_land.left_out picture_land.right_out
@file picture_file image coast.png
@set picture_blur.soft=6
Makes a picture softer, and a soft picture is a soft sound in `picture_land`. An envelope to `move` works almost like a filter there. With `edges` only the edges are left, as thin lines: good for `picture_tones`, where thin lines are tones.

## picture_color
@setup picture_plasma.out > picture_color.in; picture_color.out > picture_tones.look; picture_tones.left_out > audio_out.left; picture_tones.right_out > audio_out.right
@set picture_color.contrast=2.5 picture_color.steps=4 picture_color.light=0.6
The light and the colors. More `contrast` makes the dark places darker and the light ones lighter, so `picture_tones` gets fewer and clearer tones. `hue` turns the colors around, and there the sound moves between left and right. `steps` gives flat levels with edges between them, and `negative` turns light and dark around.

## picture_at
@setup picture_plasma.out > picture_at.in; x:lfo.out > picture_at.move_x; y:lfo.out > picture_at.move_y; saw.out > filter.in; picture_at.light > scale.in; scale.out > filter.cutoff; filter.low > gain.in; gain.out > audio_out.left; gain.out > audio_out.right
@set gain.gain=0.3 x.rate=0.3 y.rate=0.23 scale.to_low=200 scale.to_high=4000 saw.freq=110
How light a picture is in one place, for each sample. Move the place slowly with an lfo, and it is a new kind of lfo, that never does the same twice while the picture moves. Move it as fast as a tone with two sines, and it is a sound.

`light` is the softest of them. `red`, `green` and `blue` are for when you want three different things from the same place.

## picture_follow
@setup audio_in.left > picture_draw.left; audio_in.right > picture_draw.right; picture_draw.out > picture_follow.in; picture_follow.moves > scale.in; scale.out > filter.cutoff; audio_in.left > filter.in; filter.low > audio_out.left; filter.low > audio_out.right
@set scale.to_low=200 scale.to_high=6000
Watches a picture, and says how light it is, how much moves, and where. The circle shows it. Connect them to anything: what moves can open a filter, and where it moves can be left and right.

`gain` is for how much moves: more for small and slow things. `smooth` is how calmly the numbers follow.
