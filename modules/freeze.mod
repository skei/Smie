# holds the sound it hears when freeze is turned on, for as long as you like. drift makes it less like a machine

module freeze
group effects
uses fft
latency 0.05 or 0.025 0.1
tail (freeze >= 0.5f) ? 1e9f : 2.0f * latency
in signal in
in param freeze = 0 min 0 max 1 face switch
in param drift = 0.2 min 0 max 1
out signal out
state:
    fft_sound sound;
    float last_re[fft_most / 2 + 1], last_im[fft_most / 2 + 1];     // the spectrum before this one
    float turn_re[fft_most / 2 + 1], turn_im[fft_most / 2 + 1];     // how far each frequency goes from one to the next
    int frozen;
    uint32_t random;
init:
    fft_start(&s.sound,latency,sr);
    s.random = 1u;
sample:
    if (fft_next(&s.sound,in,&out)) {
      int half = s.sound.size / 2;
      float* re = s.sound.re;
      float* im = s.sound.im;
      int want = (freeze >= 0.5f);
      for (int i=0; i<=half; i++) {
        if (want) {
          if (!s.frozen) {
            float a = re[i] * s.last_re[i] + im[i] * s.last_im[i];
            float b = im[i] * s.last_re[i] - re[i] * s.last_im[i];
            float size = sqrtf(a * a + b * b);
            s.turn_re[i] = (size > 1e-20f) ? a / size : 1.0f;
            s.turn_im[i] = (size > 1e-20f) ? b / size : 0.0f;
          }
          else {
            float x = s.last_re[i], y = s.last_im[i];
            re[i] = x * s.turn_re[i] - y * s.turn_im[i];
            im[i] = x * s.turn_im[i] + y * s.turn_re[i];
            s.random = s.random * 1664525u + 1013904223u;
            float angle = drift * drift * 3.0f * ((float)(s.random >> 8) / 8388608.0f - 1.0f);
            float c = cosf(angle), d = sinf(angle);
            x = re[i] * c - im[i] * d;
            y = re[i] * d + im[i] * c;
            float before = s.last_re[i] * s.last_re[i] + s.last_im[i] * s.last_im[i];
            float after = x * x + y * y;
            float same = (after > 1e-20f) ? sqrtf(before / after) : 1.0f;     // never louder or softer
            re[i] = x * same;
            im[i] = y * same;
          }
        }
        s.last_re[i] = re[i];
        s.last_im[i] = im[i];
      }
      s.frozen = want;
      fft_finish(&s.sound);
    }
