# a robot: whatever comes in gets one pitch, freq, and keeps only its color. wire freq from notes or last_note, and it sings what you play.
# with a spectrum_contrast before it, and blur turned up, you hear less of the old pitch

module spectrum_robot
group spectrum
uses spectral
in spectrum in
in param freq = 110 min 20 max 2000 unit Hz scale log
in param mix = 1 min 0 max 1
out spectrum out
state:
    fft_spectrum made;
    double next;                                               // samples until the next click, from where this spectrum begins
sample:
    if (in) {                                                  // a row of clicks, and each has all the frequencies as strong as they are in the sound
      const int half = in->size / 2;
      const double period = (double)sr / fmax((double)freq,20.0);
      s.made.size = in->size;
      for (int i=0; i<=half; i++) s.made.re[i] = s.made.im[i] = 0.0f;
      while (s.next < 0.0) s.next += period;
      if (s.next > period) s.next = 0.0;
      for (double at=s.next; at<(double)in->size; at+=period) {
        const double angle = -6.283185307179586 * at / (double)in->size;
        const double c = cos(angle), d = sin(angle);
        double x = 1.0, y = 0.0;
        for (int i=0; i<=half; i++) {
          s.made.re[i] += (float)x;
          s.made.im[i] += (float)y;
          const double z = x * c - y * d;
          y = x * d + y * c;
          x = z;
        }
      }
      s.next -= (double)(in->size / 4);                        // the next one begins so much later
      for (int i=0; i<=half; i++) {
        const float size = sqrtf(in->re[i] * in->re[i] + in->im[i] * in->im[i]);
        const float high = (float)i / (float)half, angle = -3.1415927f * 0.004f * sr * high * high * 0.5f;        // the high ones come up to 4 ms later: a soft click
        const float c = cosf(angle) * size, d = sinf(angle) * size;
        const float a = s.made.re[i] * c - s.made.im[i] * d;
        s.made.im[i] = s.made.re[i] * d + s.made.im[i] * c;
        s.made.re[i] = a;
      }
      spectral_scale(&s.made,mix * sqrtf(1.5f * spectral_power(in) / (spectral_power(&s.made) + 1e-20f)));       // as loud as before
      for (int i=0; i<=half; i++) {
        s.made.re[i] += in->re[i] * (1.0f - mix);
        s.made.im[i] += in->im[i] * (1.0f - mix);
      }
      out = &s.made;
    }
