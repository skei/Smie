Waves that are read from a table, at any pitch, without aliasing. When a table is filled, it is made in several versions with fewer and fewer overtones, and the right one is used for each pitch. That is what `uses fft` is for.

The tables are there once, for all notes. This one has two waves made of numbers, and goes from one to the other:

```
module two_waves
group sources
uses fft wavetable
in signal freq = 110
in param place = 0.5
out signal out
tables:
    wavetable_wave waves[2];
prepare:
    float samples[wavetable_size];
    for (int i=0; i<wavetable_size; i++) samples[i] = sinf(6.2831853f * (float)i / wavetable_size);
    wavetable_fill(tables.waves[0],samples,1.0f);
    for (int i=0; i<wavetable_size; i++) samples[i] = (float)((i * 7 / wavetable_size) & 1) - 0.5f;
    wavetable_fill(tables.waves[1],samples,1.0f);
state:
    float phase;
sample:
    s.phase += freq / sr;
    if (s.phase >= 1.0f) s.phase -= 1.0f;
    out = wavetable_play(tables.waves,2,place,s.phase,freq / sr);
```
