Linear prediction. It is how the first mobile phones made speech small enough to send: guess the next sample from the last ones, and what the guess is made of turns out to be *the shape of the mouth*. Take it away, and only the buzz of the vocal cords is left. Give it to something else, and that speaks.

A whisper, made of any voice:

```
module whisper
group effects
uses fft lpc
in signal in
out signal out
state:
    lpc_sound voice;
    lpc_shape shape;
    lpc_filter bare;
    lpc_filter full;
    uint32_t seed;
init:
    lpc_start(&s.voice,sr);
    s.seed = 1;
sample:
    if (lpc_hear(&s.voice,in)) lpc_find(&s.voice,&s.shape,24,60.0f,1.0f);
    lpc_move(&s.shape);
    lpc_take(&s.bare,&s.shape,in);
    s.seed = s.seed * 1664525u + 1013904223u;
    float hiss = ((float)(s.seed >> 8) / 8388608.0f - 1.0f) * 1.7f * s.shape.loud;
    out = lpc_give(&s.full,&s.shape,hiss);
```
