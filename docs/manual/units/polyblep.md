{^polyblamp}Two small functions against *aliasing*. A wave that jumps, like a saw, has overtones without end, and the ones that are too high for the sample rate come back as false tones. `polyblep` rounds the two samples around the jump by just the right amount, and most of it is gone, for nearly no cost.

**And yes, there is a polyblamp.** `polyblamp(t,dt)` is in the same file, and there is a module called `polyblamp` too. It does the same for *corners*, as in a triangle: where the wave doesn't jump, but turns.

A square wave with both of its jumps:

```
module clean_square
group sources
uses polyblep
in signal freq = 110
out signal out
state:
    float phase;
sample:
    float step = freq / sr;
    s.phase += step;
    if (s.phase >= 1.0f) s.phase -= 1.0f;
    float half = s.phase + 0.5f;
    if (half >= 1.0f) half -= 1.0f;
    out = (s.phase < 0.5f) ? 1.0f : -1.0f;
    out += polyblep(s.phase,step);
    out -= polyblep(half,step);
```
