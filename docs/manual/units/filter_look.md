The curve of a filter, with a dot to drag: sideways is the cutoff, and up is the resonance. `filter`, `ladder` and `multi_filter` have it, and it is made for filters of your own too.

The filter has to say how loud it is at each place, in dB, as a list. Two kinds are calculated already: `filter_look_two` for a state variable filter, 12 dB per octave, and `filter_look_four` for four small ones after each other. Anything else is a formula of your own, or two of these added together.

```
module bright_filter
group filters
uses filter_look
in signal in
in param cutoff = 2000 min 20 max 18000 unit Hz scale log
in param resonance = 0.4 min 0 max 0.95
out signal out
size 240 100
state:
    float a;
    float b;
sample:
    const float g = tanf(3.14159265f * fminf(cutoff,0.45f * sr) / sr), k = 2.0f - 2.0f * resonance;
    const float band = (s.a + g * (in - s.b)) / (1.0f + g * (g + k)), low = s.b + g * band;
    s.a = 2.0f * band - s.a;
    s.b = 2.0f * low - s.b;
    out = in - k * band - low;
gfx:
    float db[FILTER_LOOK];
    const float k = 2.0f - 2.0f * resonance;
    for (int i=0; i<FILTER_LOOK; i++) db[i] = filter_look_two(filter_look_freq(i),cutoff,k,1,-k,-1,sr);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    filter_look_main(gfx,db,0,0,gfx_w,gfx_h);
    filter_look_dot(gfx,cutoff,resonance,0,0,gfx_w,gfx_h);
mouse:
    filter_look_mouse(mouse,&cutoff,&resonance,2000.0f,0.4f,0,0,gfx_w,gfx_h);
```
