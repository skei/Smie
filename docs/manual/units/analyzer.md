Which frequencies there are, as a shape to put behind something else, from 20 Hz at the left to 20000 Hz at the right. `spectrum` is almost nothing but this, and it is behind the curves in `equalizer`, `filter`, `ladder`, `multi_filter` and the `band_` modules.

It only makes the shape. The color is yours, and so is what comes on top. `analyzer_x` is the place of a frequency, and `analyzer_freq` the frequency at a place, so everything fits together.

```
module hum_finder
group look
uses gfx analyzer
in signal in
in param hum = 50 min 20 max 20000 unit Hz scale log
size 240 100
state:
    analyzer_past past;
sample:
    analyzer_add(&s.past,in);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    analyzer_lines(gfx,0,0,gfx_w,gfx_h);
    analyzer_shape(gfx,&s.past,sr,-84.0f,6.0f,1,0,0,gfx_w,gfx_h);
    gfx_theme(gfx_accent,0.5f);
    gfx_fill();
    gfx_theme(gfx_second,1.0f);
    gfx_rect(analyzer_x(hum,0,gfx_w),0,1,gfx_h);
```
