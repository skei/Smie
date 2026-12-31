# controls

Things to turn and push, in the graph itself. You need them less than you think, because every blue param has its own knob on the module already. They are for when *one* knob should move several things, or when a number should have a name and a place.

**On the plugin.** To get a knob on the plugin, so it can be automated and seen on the front, right-click a param and choose *Knob on the plugin*. That works on the params of all modules, and also on `value` in these.

![](controls)

## knob
@setup knob.out > scale1:scale.in; knob.out > drive.drive; scale1.out > filter.cutoff; audio_in.left > drive.in; drive.out > filter.in; filter.low > audio_out.left
@set knob.low=1 knob.high=10 scale1.from_low=1 scale1.from_high=10 scale1.to_low=8000 scale1.to_high=800
A knob in the graph. Connect it to as many params as you want. In the picture it drives harder, and closes the filter at the same time, so one knob called *Dirt* does what you would have done with two hands. This is often called a macro, and good plugins have few of them.

`low` and `high`, what comes out at each end, are in the inspector.

## slider
@setup slider.out > saw.freq; saw.out > gain.in; gain.out > audio_out.left
@set slider.low=55 slider.high=440 gain.gain=0.2
The same as `knob`, but it looks like a slider.

## number
@setup number.out > sine.freq; sine.out > gain.in; gain.out > audio_out.left
@set number.value=432 gain.gain=0.2
A number. Click on it to type another one. For things that are set once: a frequency, a ratio, 0.5.

## onoff
@setup onoff.out > smooth.in; audio_in.left > multiply.a; smooth.out > multiply.b; multiply.out > audio_out.left
@set onoff.on=1
1 when it is on, and 0 when it is off. In the picture it turns the sound on and off, with a `smooth` so it doesn't click.

To turn off a whole part of the graph, and save the work it takes, there is something better: put it in a container, and choose *On and off* in the inspector.

## button
@setup button.out > stutter.now; audio_in.left > stutter.left; audio_in.right > stutter.right; stutter.left_out > audio_out.left; stutter.right_out > audio_out.right
@knobs no
1 while it is held down, then 0. Connect it to a gate: to `envelope`, to `freeze`, to `now` in a `stutter`.

## dial
@setup dial.out > gain.gain; audio_in.left > gain.in; gain.out > audio_out.left
@set dial.value=0.6
A knob that draws itself. It does the same as `knob`, from 0 to 1, but the picture is made by the module, in ten lines of `gfx:`. Copy it, and draw your own. If you would rather use a picture of a knob from a file, that is done on the front, see [[Knobs, front and presets]].

## meter
@setup audio_in.left > meter.in; meter.out > audio_out.left
Shows how loud something is, from -60 dB to 0 dB. It is red when it is too loud. The sound goes through it untouched, so it can sit anywhere on the way.
@more decibel

## xy_pad
@setup xy_pad.x_out > across:scale.in; across.out > filter.cutoff; xy_pad.y_out > drive.drive; audio_in.left > filter.in; filter.low > drive.in; drive.out > gain.in; gain.out > audio_out.left
@set across.to_low=200 across.to_high=9000 xy_pad.x=0.6 xy_pad.y=0.3 gain.gain=0.5
@hide gain
A pad with two directions, as on a touch screen. `x_out` and `y_out` go from 0 to 1, and `gate` is open while you hold it. Two things that move together under one finger is another kind of playing than two knobs.

Choose *path* in `play`, and the dot walks by itself, along points that you put there. Click for a new one, drag it, and double-click to take it away. It follows the song (`beats`) or a time of its own (`seconds`), round and round or back and forth.

**Try this**

- `let_go` on *middle*: the dot jumps home when you let go. With `glide` it floats home.
- `gate` to the send of an echo: only what happens while you hold it gets echoes.
- The path as an lfo with two outputs that belong together: `x_out` to the pan, `y_out` to the loudness, and the sound walks around you.
- `path` is all of the path, in a yellow wire. To `path` on `terrain` it is the way through the landscape, once for each wave.

Choose a picture for `back` and `dot` in the inspector, and it looks like something else. The example `finger` has a night sky and a glass ball.

See `examples/effects/hand` and `examples/instruments/finger`.
@more kaosspad

## range
@setup lfo.out > unit:scale.in; unit.out > range.in; range.out > filter.cutoff; audio_in.left > filter.in; filter.band > audio_out.left
@set range.from=0.3 range.to=0.7 lfo.rate=0.5 unit.from_low=-1 filter.resonance=0.6
A slider with two ends: *from where to where*. Drag an end, or the middle to move both. A double-click makes it as wide as it can be.

It can do two jobs. `low`, `high` and `middle` are the numbers themselves, for a filter with two edges, like `spectrum_band`. And what comes into `in`, from 0 to 1, comes out as a place between the ends. So it is a `scale` that can be seen and dragged, and it is the best way to say how far an lfo should move something.

With `kind` on *frequency*, each octave is as wide as the others, which is how ears want it. *whole* gives whole numbers, for steps and semitones.

## film_knob
@setup film_knob.out > filter.cutoff; audio_in.left > filter.in; filter.low > audio_out.left
@set film_knob.low=100 film_knob.high=6000 film_knob.value=0.4
A knob that looks the way you want. The picture is a film strip: a .png file with all the frames below each other, or beside each other, from all the way down to all the way up. Choose the file in the inspector, or with the right button. There are many to find, made for other plugins, and free programs that make them.

The frames are counted by themselves when they are square. For other shapes, write the number in `count`. A film with two frames is a switch.

`low` and `high` are what comes out. For the front of a plugin you don't need this module: any knob there can have a film. It is for the graph, and for a knob that does something else than one param.

See *Your own pictures in a widget* in `docs/modules.md`.
@more spritesheet

## film_meter
@setup audio_in.left > film_meter.in; film_meter.out > audio_out.left
Shows how loud it is with a film strip. The first frame is silent, and the last one is as loud as it gets. The green eye comes with it: old radios had a small tube like that, to show how well a station came in, and the shadow closes when it is strong.

`least` is how loud the first frame is, and `fall` is how slowly it goes back. With `shows` on *number* it shows a number from 0 to 1 instead, such as an `lfo`, an `envelope`, or an `expression`. So a film of a flower that opens, or a face, can follow what you play.

The sound goes through unchanged.

See `examples/effects/radio`.
@more magiceye vumeter
