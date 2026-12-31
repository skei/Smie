For modules with a spectrum in and out. It finds the tones in it, one at a time, and moves each of them by itself, with all that belongs to it. That is the difficult part of anything that changes pitch. There are some small things too: random numbers, how loud all of it is, and where a frequency is as the ear hears it.

This one stretches the overtones away from each other, so everything becomes a bell. The lowest ones stay where they are:

```
module stretched
group spectrum
uses spectral
in spectrum in
in param much = 0.05 min -0.2 max 0.2
out spectrum out
state:
    spectral_tones tones;
    fft_spectrum made;
sample:
    if (in) {
      int from = 0, until;
      float hz;
      spectral_begin(&s.tones,in,&s.made);
      while (spectral_next(&s.tones,in,sr,&from,&until,&hz)) {
        const float want = 100.0f * powf(fmaxf(hz,1.0f) / 100.0f,1.0f + much);
        spectral_move(&s.tones,in,&s.made,sr,from,until,want - hz);
        from = until;
      }
      out = &s.made;
    }
```
