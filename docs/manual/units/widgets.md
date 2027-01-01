Things to drag in a picture: a pad with two directions, a path through points, a curve you draw and bend, a bar with two ends, a row of numbers to choose from, squares to paint, squares with an amount, bars to draw across, piano keys to click on, and an envelope with corners and lines to drag. There is no sound in it. For each there is one function that draws, one that says what the mouse is over, and one for the mouse, and they are used by `xy_pad`, `range`, `bend`, `curve_points`, `time_curve`, `bars`, `overtones`, `in_key`, `matrix`, `mod_matrix`, `life`, `drum_grid`, `sequencer`, `envelope` and `bent_envelope`.

They can have pictures of your own too: `widget_back` for what is behind, `widget_dot` for what you drag, and `widget_film` for a film strip. See *Your own pictures in a widget* in `docs/modules.md`.

So making your own effect with its own face is no longer the difficult part. A longer example, a tremolo where you draw the shape, is in [[Widgets for your own modules]]. Here is the shortest one, a pad that moves a filter:

```
module pad_filter
group filters
uses gfx widgets
in signal in
in param across = 0.5
in param up = 0.3
out signal out
size 160 160
state:
    float low;
    float band;
sample:
    float f = 2.0f * sinf(3.1415927f * fminf(100.0f * powf(80.0f,across),sr * 0.16f) / sr);
    s.low += f * s.band;
    s.band += f * (in - s.low - (1.0f - 0.95f * up) * s.band);
    out = s.low;
gfx:
    widget_grid(gfx,0,0,gfx_w,gfx_h,4,4);
    widget_pad_draw(gfx,across,up,mouse_down,0,0,gfx_w,gfx_h);
mouse:
    if (mouse_down) { across = widget_pad_x(mouse_x,0,gfx_w); up = widget_pad_y(mouse_y,0,gfx_h); }
```
