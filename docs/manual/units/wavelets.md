The other way of looking at a sound: not as frequencies, but as octaves in time. An fft hears everything equally slowly. A wavelet hears high tones quickly and low tones slowly, which is much closer to what an ear does. So a drum hit is still a hit after you have changed it.

This lets only every second octave through:

```
module every_second_octave
group effects
uses wavelets
latency 0.045
tail 0.1
in signal in
out signal out
state:
    wavelets_sound sound;
init:
    wavelets_start(&s.sound,0.045f,sr);
sample:
    if (wavelets_next(&s.sound,in,&out)) {
      for (int i=0; i<=s.sound.levels; i+=2) {
        for (int n=0; n<s.sound.count[i]; n++) s.sound.list[i][n] = 0.0f;
      }
      wavelets_finish(&s.sound);
    }
```

It also has a wire of its own, for the modules that are called `wavelets_`. In them each module does one thing, as with a spectrum.
