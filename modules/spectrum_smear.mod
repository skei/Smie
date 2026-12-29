# each frequency dies away slowly, and by itself. like a room without walls: no echoes, only the tones

module spectrum_smear
group spectrum
tail time
in spectrum in
in param time = 2 min 0.05 max 20 unit s scale log      # until it is 60 dB softer
in param mix = 0.5 min 0 max 1
out spectrum out
state:
    fft_spectrum made;
    float sizes[fft_most / 2 + 1];
    uint32_t random;
init:
    s.random = 1u;
sample:
    if (in) {
      float slow = powf(0.001f,(float)(in->size / 4) / (time * sr));
      float fresh = sqrtf(1.0f - slow * slow);                 // as loud as what comes in, after a while
      s.made.size = in->size;
      for (int i=0; i<=in->size/2; i++) {
        float power = in->re[i] * in->re[i] + in->im[i] * in->im[i];
        s.sizes[i] = sqrtf(s.sizes[i] * s.sizes[i] * slow * slow + power * fresh * fresh);
        s.random = s.random * 1664525u + 1013904223u;
        float angle = 6.2831853f * (float)(s.random >> 8) / 16777216.0f;
        float size = s.sizes[i] * mix * 2.0f;                  // the pieces don't fit exactly, and that takes some of it
        s.made.re[i] = in->re[i] * (1.0f - mix) + cosf(angle) * size;
        s.made.im[i] = in->im[i] * (1.0f - mix) + sinf(angle) * size;
      }
      out = &s.made;
    }
