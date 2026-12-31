A sheet with 2 to 8 points in each direction, that are pulled up and down. You give it two numbers from 0 to 1, how far to the right and how far in, and it says how high it is there. It is what is inside `surface`.

It has no picture. That is in `surface_look`, so a module without one can use it too. Here is a tremolo that is never the same twice: two slow waves walk around on a random piece of ground, and it is how loud the sound is:

```
module wander
group effects
uses surface
in signal in
in param rate = 0.7 min 0.05 max 10 unit Hz scale log
in param shape = 7 min 0 max 7 show hill/slope/corner/saddle/stairs/waves/flat/random
out signal out
state:
    float grid[64];
    float made;
    float height[64];
    float at_x;
    float at_y;
block:
    surface_make(s.height,s.made,shape,6,s.grid);
sample:
    s.at_x += rate / sr;
    s.at_y += rate * 0.618f / sr;
    if (s.at_x >= 1.0f) s.at_x -= 1.0f;
    if (s.at_y >= 1.0f) s.at_y -= 1.0f;
    out = in * surface_read(s.grid,6,1,0.5f + 0.5f * sinf(6.2831853f * s.at_x),0.5f + 0.5f * sinf(6.2831853f * s.at_y));
```
