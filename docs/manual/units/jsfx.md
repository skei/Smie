What a script from Reaper needs to live in a module. `tools/jsfx_to_mod.py` writes modules that use it, and you only need to know it when you change one of those. How to use the converter is in `docs/jsfx.md`.

It has the arithmetic that isn't the same as in C (numbers that are almost equal are equal, and `%`, `|` and `<<` work on whole numbers), a memory that can't be read or written outside its end, the notes in and out, and a screen with points to draw on.

A script can draw by itself in this way too:

```
module old_screen
group pictures
uses jsfx
in signal in
size 160 100
state:
    jsfx_pen pen;
    unsigned int points[160 * 100];
    float now;
sample:
    s.now = in;
gfx:
    jsfx_pen* const pen = (jsfx_pen*)&s.pen;
    unsigned int* const points = (unsigned int*)s.points;
    jsfx_begin(pen,points,160,100);
    pen->r = 1.0; pen->g = 0.6; pen->b = 0.2;
    jsfx_circle(pen,points,80,50,20.0 + 20.0 * fabs((double)s.now),1);
    pen->x = 4; pen->y = 4;
    jsfx_text(pen,"hello");
    jsfx_show(pen,points);
```

For a new module, the functions in `gfx` are better: they are smooth, and just as sharp in any size.
