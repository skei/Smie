More to draw with, for modules that have a picture. Everything in it is built from the few functions that all modules have, so it looks right in all themes, sharp at all sizes, and is the same in exported plugins. The module `gallery` shows all of it: open it, and copy from its code.

A clock that shows where we are in the bar:

```
module bar_clock
group look
uses gfx
out signal out
size 80 80
sample:
    out = (float)(fmod(song_beat,4.0) / 4.0);
state:
    float unused;
gfx:
    float part = (float)fmod(gfx_time * 0.5,1.0);
    gfx_theme(gfx_back,1.0f);
    gfx_box(0,0,gfx_w,gfx_h,8);
    gfx_theme(gfx_dim,0.4f);
    gfx_ring(gfx_w * 0.5f,gfx_h * 0.5f,30,24);
    gfx_theme(gfx_accent,1.0f);
    gfx_pie(gfx_w * 0.5f,gfx_h * 0.5f,22,-1.5708f,-1.5708f + 6.2832f * part);
```
