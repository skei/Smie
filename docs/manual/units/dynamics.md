The picture that `compressor`, `gate` and `limiter` have in common: the sound scrolls by, and there are lines and dots to drag. The look of them is here, and the sound is in the modules. The dots and the small texts are used in several other modules too.

`dynamics_level` and `dynamics_level_mouse` are all of it in one: the sound, with a threshold on it that can be dragged. `level_gate` is the shortest module with them. For the dragging itself there is [the unit drag](#unit-drag), and for other things to drag [the unit widgets](#unit-widgets).

A picture of the last seconds, for any sound:

```
module past_loudness
group look
uses dynamics
in signal in
size 200 80
state:
    dynamics_past past;
sample:
    dynamics_add(&s.past,fabsf(in),in,in,0.0f,sr);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    dynamics_draw(gfx,&s.past,0,0,gfx_w,gfx_h,-60.0f,0.0f);
```
