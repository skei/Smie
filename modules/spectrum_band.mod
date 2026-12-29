# only what is between low and high is left. much steeper than an ordinary filter

module spectrum_band
group spectrum
in spectrum in
in param low = 200 min 20 max 20000 unit Hz scale log
in param high = 4000 min 20 max 20000 unit Hz scale log
in param inside = 0 min 0 max 1 face switch        # 1: take away what is between them, and keep the rest
out spectrum out
state:
    fft_spectrum made;
sample:
    if (in) {
      float hz = sr / (float)in->size;
      s.made.size = in->size;
      for (int i=0; i<=in->size/2; i++) {
        float up = ((float)i * hz - low) / hz + 0.5f;          // one step wide on both sides
        float down = (high - (float)i * hz) / hz + 0.5f;
        float volume = fminf(fminf(fmaxf(up,0.0f),fmaxf(down,0.0f)),1.0f);
        if (inside >= 0.5f) volume = 1.0f - volume;
        s.made.re[i] = in->re[i] * volume;
        s.made.im[i] = in->im[i] * volume;
      }
      out = &s.made;
    }
