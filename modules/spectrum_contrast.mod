# what is loud becomes louder, and what is soft softer, for each frequency. 1 changes nothing, high contrast leaves only a few pure tones,
# and at 0 all of them are just as loud: a wall of everything that was hidden. blur does the opposite of sharp: it smears each one over the
# ones beside it. all of it together is as loud as before

module spectrum_contrast
group spectrum
uses spectral
in spectrum in
in param contrast = 2 min 0 max 5
in param blur = 0 min 0 max 1                                  # up to an octave
out spectrum out
state:
    fft_spectrum made;
    float sum[fft_most / 2 + 2];
sample:
    if (in) {
      const int half = in->size / 2;
      const float before = spectral_power(in);
      s.made.size = in->size;
      if (before < 1e-12f) {                                   // silence stays silent
        for (int i=0; i<=half; i++) s.made.re[i] = s.made.im[i] = 0.0f;
      }
      else {
        for (int i=0; i<=half; i++) s.sum[i + 1] = s.sum[i] + in->re[i] * in->re[i] + in->im[i] * in->im[i];
        const float wide = powf(2.0f,blur * 0.5f), least = before * 1e-11f;
        for (int i=0; i<=half; i++) {
          const float now = in->re[i] * in->re[i] + in->im[i] * in->im[i];
          float want = now;
          if (blur > 0.0f) {
            const int from = (int)((float)i / wide), until = (int)ceilf((float)i * wide);
            const int last = (until < half) ? until : half;
            want = fmaxf(s.sum[last + 1] - s.sum[from],0.0f) / (float)(last + 1 - from);
          }
          const float x = powf((want + 1e-30f) / before,contrast * 0.5f) / sqrtf(now + least);
          s.made.re[i] = in->re[i] * x;
          s.made.im[i] = in->im[i] * x;
        }
        spectral_scale(&s.made,sqrtf(before / (spectral_power(&s.made) + 1e-30f)));
      }
      out = &s.made;
    }
