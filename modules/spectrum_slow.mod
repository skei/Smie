# each frequency can only get louder so fast, and softer so fast. a slow rise takes away the hits, like bowing everything, and with a slow fall
# the tones ring on by themselves, as strings that nobody stops

module spectrum_slow
group spectrum
uses spectral
tail fall
in spectrum in
in param rise = 0 min 0 max 5 unit s                           # until it is there
in param fall = 2 min 0 max 20 unit s                          # until it is 60 dB softer
out spectrum out
state:
    fft_spectrum made;
    float size[fft_most / 2 + 1];
    float last_re[fft_most / 2 + 1], last_im[fft_most / 2 + 1];
    float turn_re[fft_most / 2 + 1], turn_im[fft_most / 2 + 1];      // how far each goes from one spectrum to the next
sample:
    if (in) {
      const float step = (float)(in->size / 4) / sr;
      const float up = (rise > step) ? 1.0f - expf(-3.0f * step / rise) : 1.0f;
      const float down = (fall > step) ? powf(0.001f,step / fall) : 0.0f;
      s.made.size = in->size;
      for (int i=0; i<=in->size/2; i++) {
        const float re = in->re[i], im = in->im[i], now = sqrtf(re * re + im * im);
        const float before = s.size[i];
        float want = (now > before) ? before + (now - before) * up : fmaxf(now,before * down);
        if (want < 1e-9f) want = 0.0f;
        float c = 1.0f, d = 0.0f;
        if ((now > 1e-12f) && (now >= want * 0.7f)) {          // it is still in the sound
          c = re / now;
          d = im / now;
          s.turn_re[i] = c * s.last_re[i] + d * s.last_im[i];
          s.turn_im[i] = d * s.last_re[i] - c * s.last_im[i];
        }
        else if (want > 0.0f) {                                // it rings on, with the frequency it had
          c = s.last_re[i] * s.turn_re[i] - s.last_im[i] * s.turn_im[i];
          d = s.last_re[i] * s.turn_im[i] + s.last_im[i] * s.turn_re[i];
          const float length = sqrtf(c * c + d * d);
          if (length > 0.001f) { c /= length; d /= length; }
          else { c = 1.0f; d = 0.0f; }
        }
        s.size[i] = want;
        s.last_re[i] = c;
        s.last_im[i] = d;
        s.made.re[i] = c * want;
        s.made.im[i] = d * want;
      }
      out = &s.made;
    }
