# higher or lower, without changing how long it lasts. best with one voice or instrument at a time

module pitch_shift
group effects
uses fft
latency 0.05 or 0.025 0.1
tail 2.0f * latency
in signal in
in param shift = 0 min -24 max 24 unit st
in param fine = 0 min -100 max 100 unit ct
out signal out
state:
    fft_sound sound;
    float re[fft_most / 2 + 1], im[fft_most / 2 + 1];
    float size[fft_most / 2 + 1];
    float last[fft_most / 2 + 1];         // the angles in the spectrum before this one, in rounds
    float turn[fft_most / 2 + 1];         // how far each frequency has been turned
init:
    fft_start(&s.sound,latency,sr);
sample:
    if (fft_next(&s.sound,in,&out)) {
      int half = s.sound.size / 2;
      float ratio = powf(2.0f,(shift + fine * 0.01f) / 12.0f);
      for (int i=0; i<=half; i++) {
        s.re[i] = s.sound.re[i];
        s.im[i] = s.sound.im[i];
        s.size[i] = s.re[i] * s.re[i] + s.im[i] * s.im[i];
        s.sound.re[i] = s.sound.im[i] = 0.0f;
      }

      // each tone is a peak, with something on both sides that belongs to it. all of it is moved together

      for (int from=0; from<=half; ) {
        int top = from;
        while ((top < half) && (s.size[top + 1] >= s.size[top])) top++;
        int until = top + 1;
        while ((until <= half) && (s.size[until] < s.size[until - 1])) until++;
        float more = atan2f(s.im[top],s.re[top]) / 6.2831853f - s.last[top] - (float)(top & 3) * 0.25f;     // a frequency turns top/4 rounds from one spectrum to the next
        more -= floorf(more + 0.5f);
        float move = ((float)top + more * 4.0f) * (ratio - 1.0f);
        float turn = s.turn[top] + move * 0.25f;
        turn -= floorf(turn);
        int whole = (int)floorf(move);
        float part = move - (float)whole;
        float c = cosf(6.2831853f * turn), d = sinf(6.2831853f * turn);
        if (whole & 1) { c = -c; d = -d; }
        for (int i=from; i<until; i++) {
          float a = s.re[i] * c - s.im[i] * d;
          float b = s.re[i] * d + s.im[i] * c;
          int to = i + whole;                                  // between two of them: a part in each
          if ((to >= 0) && (to <= half)) { s.sound.re[to] += a * (1.0f - part); s.sound.im[to] += b * (1.0f - part); }
          if ((to >= -1) && (to < half)) { s.sound.re[to + 1] -= a * part; s.sound.im[to + 1] -= b * part; }
          s.last[i] = atan2f(s.im[i],s.re[i]) / 6.2831853f;
          s.turn[i] = turn;
        }
        from = until;
      }
      fft_finish(&s.sound);
    }
