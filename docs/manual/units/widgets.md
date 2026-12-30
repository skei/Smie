Things to drag in a picture: a pad with two directions, a path through points, a curve you draw and bend, and a bar with two ends. There is no sound in it. For each there is one function that draws, one that says what the mouse is over, and one for the mouse, and they are used by `xy_pad`, `range`, `bend` and `curve_points`.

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
