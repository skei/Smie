The Fourier transform: a sound becomes a list of how much there is of each frequency, and back. All that has to do with spectrums is built on this one. It is small and plain, about a hundred lines, and quick enough for real use.

`fft_sound` does the difficult part around it: collecting samples, cutting them into pieces that overlap, making the ends soft, and putting it all together again. You only change the numbers in the middle.

This keeps only what is louder than a limit, so a noisy recording becomes a choir of glass:

```
module only_loud
group spectrum
uses fft
latency 0.05
tail 0.1
in signal in
in param limit = -40 min -90 max 0 unit dB
out signal out
state:
    fft_sound sound;
init:
    fft_start(&s.sound,0.05f,sr);
sample:
    if (fft_next(&s.sound,in,&out)) {
      float low = powf(10.0f,limit / 20.0f) * (float)s.sound.size * 0.25f;
      for (int i=0; i<=s.sound.size/2; i++) {
        float re = s.sound.re[i], im = s.sound.im[i];
        if (re * re + im * im < low * low) s.sound.re[i] = s.sound.im[i] = 0.0f;
      }
      fft_finish(&s.sound);
    }
```
