# whispers: the frequencies are as strong as before, but nothing holds them together in time any more. a voice loses its pitch, and becomes breath.
# a long latency in to_spectrum makes a cloud of it, and a short one a whisper you can understand

module spectrum_whisper
group spectrum
uses spectral
in spectrum in
in param amount = 1 min 0 max 1
in param from = 20 min 20 max 20000 unit Hz scale log          # only above this frequency
out spectrum out
state:
    fft_spectrum made;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
sample:
    if (in) {
      const float most = 3.1415927f * amount, first = from * (float)in->size / sr;
      const float same = (most > 0.001f) ? sinf(most) / most : 1.0f;                       // how much of the old wave is left
      const float volume = 1.0f / sqrtf(same * same + 0.25f * (1.0f - same * same));       // the pieces don't fit any more, and that takes some of it
      s.made.size = in->size;
      for (int i=0; i<=in->size/2; i++) {
        const float angle = most * (2.0f * spectral_random(&s.seed) - 1.0f);
        const int is_in = ((float)i >= first) && (amount > 0.0f);
        const float c = is_in ? cosf(angle) * volume : 1.0f, d = is_in ? sinf(angle) * volume : 0.0f;
        s.made.re[i] = in->re[i] * c - in->im[i] * d;
        s.made.im[i] = in->re[i] * d + in->im[i] * c;
      }
      out = &s.made;
    }
