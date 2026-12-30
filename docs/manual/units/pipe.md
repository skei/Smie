What all instruments that are blown, plucked or bowed have in common: a wave that goes to the end, turns, and comes back. A guitar string and an organ pipe are the same thing here. The difference is what happens at the ends.

`pipe_wait` is the clever part. A filter in the loop makes the sound a little late, and then the tone is too low. This says how much, so you can take it away again, and be in tune.

The oldest one there is, a plucked string (Karplus and Strong, 1983):

```
module small_string
group physical
uses pipe
in signal gate
in signal freq = 110
in param bright = 4000 min 500 max 12000 unit Hz scale log
out signal out
state:
    pipe_line line;
    float low;
    float noise;
    float before;
    uint32_t seed;
init:
    s.seed = 1;
sample:
    float length = sr / fmaxf(freq,20.0f), pole = pipe_pole(bright,sr);
    if ((gate > 0.5f) && (s.before <= 0.5f)) s.noise = length;
    s.before = gate;
    float x = pipe_read(&s.line,length - pipe_wait(pole,freq,sr));
    x = 0.995f * pipe_low(&s.low,x,pole);
    if (s.noise > 0.0f) { x += 0.5f * pipe_noise(&s.seed); s.noise -= 1.0f; }
    pipe_write(&s.line,x);
    out = x;
```
