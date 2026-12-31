A point that runs around in a landscape, once for each wave, and how high the ground is there is the sound. The unit has what is difficult: the ground in several sizes, so high notes don't get false tones, a loop that is smaller for them too, and a sound that is about as loud everywhere.

The landscape can be a table, which you fill in `prepare:`, or a function that is calculated while it plays. This one has a table, with a hill in each corner of a chessboard:

```
module chess_land
group sources
uses landscape
in param freq = 110 min 20 max 5000 unit Hz scale log
in param size = 0.4 min 0.01 max 1 smooth 0.02
out signal out
tables:
    float land[landscape_all];
prepare:
    for (int i=0; i<landscape_size*landscape_size; i++) {
      const float x = 6.2831853f * (float)(i % landscape_size) / 256.0f, y = 6.2831853f * (float)(i / landscape_size) / 256.0f;
      tables.land[i] = tanhf(4.0f * sinf(2.0f * x) * sinf(2.0f * y));
    }
    landscape_soften(tables.land);
state:
    float phase;
sample:
    const float radius = landscape_radius(size,6.2831853f * 256.0f * freq / sr);
    float x, y;
    landscape_orbit(s.phase,1.0f,0.0f,1.0f,0.0f,&x,&y);
    out = 0.3f * landscape_read(tables.land,landscape_level(radius * 6.2831853f * 256.0f * freq / sr),0.3f + radius * x,0.4f + radius * y);
    s.phase += freq / sr;
    if (s.phase >= 1.0f) s.phase -= 1.0f;
```

For a path from a wire instead of the loop, there are `landscape_path_new`, `landscape_path_move` and `landscape_place`. They do nothing until something is connected. How they are used is at the top of `units/landscape.h`, and `plasma_land` is a short example.
