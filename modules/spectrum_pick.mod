# makes one spectrum of two, by choosing for each frequency: the one that is louder, the softer one, or a without what is in b.
# louder is a mix where nothing gets in the way of anything else. without makes room: a pad without what is in the voice, or a sound without its hiss

module spectrum_pick
group spectrum
uses spectral
in spectrum a
in spectrum b
in param kind = 0 min 0 max 2 show louder/softer/without
in param level = 0 min -40 max 40 unit dB                      # how loud b is
out spectrum out
state:
    fft_spectrum other;
    fft_spectrum made;
sample:
    if (b) s.other = *b;
    if (a) {
      const int is_same = (s.other.size == a->size);           // 0 if nothing is connected to b
      const int how = (int)(kind + 0.5f);
      const float volume = is_same ? powf(10.0f,level / 20.0f) : 0.0f;
      s.made.size = a->size;
      for (int i=0; i<=a->size/2; i++) {
        const float re = s.other.re[i] * volume, im = s.other.im[i] * volume;
        const float first = a->re[i] * a->re[i] + a->im[i] * a->im[i], second = is_same ? re * re + im * im : 0.0f;
        float x = 1.0f;                                        // of a. below 0 it is b
        if (how == 0) x = (first >= second) ? 1.0f : -1.0f;
        if (how == 1) x = (first <= second) ? 1.0f : -1.0f;
        if (how == 2) x = (first > second) ? 1.0f - sqrtf(second / first) : 0.0f;
        s.made.re[i] = (x >= 0.0f) ? a->re[i] * x : is_same ? re : 0.0f;
        s.made.im[i] = (x >= 0.0f) ? a->im[i] * x : is_same ? im : 0.0f;
      }
      out = &s.made;
    }
