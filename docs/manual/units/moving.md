Pictures on wires: what `in picture` and `out picture` point at, and how to read, make and show them. It comes by itself when a module has a pin like that. How it works is in [[Wires with a picture]].

This one makes a picture, a sun that goes up and down with a signal:

```
module sun
group pictures
uses gfx
in signal height
in param size = 0.2 min 0.01 max 0.5
out picture out
size 120 120
state:
    moving_maker maker;
    float y;
sample:
    const moving_work work = moving_begin(&s.maker,sr,30.0f);
    if (work.is_new) s.y = 0.5f - 0.4f * height;
    for (int i=work.first; i<work.last; i++) {
      const float a = moving_x(i) - 0.5f, b = moving_y(i) - s.y;
      const float light = 1.0f - 8.0f * (sqrtf(a * a + b * b) - size);
      moving_set(&s.maker,i,light,0.7f * light,0.2f * light);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
```

`moving_set` keeps the numbers between 0 and 1, and finds out how light it is.
