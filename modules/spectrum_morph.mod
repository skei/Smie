# from one sound to another, through what they have in common. in the middle, a frequency has to be in both to be loud

module spectrum_morph
group spectrum
in spectrum a
in spectrum b
in param morph = 0.5 min 0 max 1
out spectrum out
state:
    fft_spectrum other;
    fft_spectrum made;
sample:
    if (b) s.other = *b;
    if (a) {
      int same = (s.other.size == a->size);                    // 0 if nothing is connected to b
      s.made.size = a->size;
      for (int i=0; i<=a->size/2; i++) {
        float re = same ? s.other.re[i] : 0.0f, im = same ? s.other.im[i] : 0.0f;
        float first = a->re[i] * a->re[i] + a->im[i] * a->im[i] + 1e-12f;
        float second = re * re + im * im + 1e-12f;
        float want = powf(first,(1.0f - morph) * 0.5f) * powf(second,morph * 0.5f);
        if (morph >= 0.5f) want /= sqrtf(second);              // the angles are from the one it is closest to
        else { want /= sqrtf(first); re = a->re[i]; im = a->im[i]; }
        s.made.re[i] = re * want;
        s.made.im[i] = im * want;
      }
      out = &s.made;
    }
