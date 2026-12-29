# moves all frequencies just as many Hz. the overtones don't fit any more, so it sounds like metal and bells.
# use pitch_shift to change the note

module spectrum_shift
group spectrum
in spectrum in
in param shift = 100 min -2000 max 2000 unit Hz
out spectrum out
state:
    fft_spectrum made;
    float turn;
sample:
    if (in) {
      int half = in->size / 2;
      float move = shift * (float)in->size / sr;
      s.turn += move * 0.25f;                                  // from one spectrum to the next
      s.turn -= floorf(s.turn);
      int whole = (int)floorf(move);
      float part = move - (float)whole;
      float c = cosf(6.2831853f * s.turn), d = sinf(6.2831853f * s.turn);
      if (whole & 1) { c = -c; d = -d; }
      s.made.size = in->size;
      for (int i=0; i<=half; i++) {                            // between two of them: a part of each
        int from = i - whole;
        float re = 0.0f, im = 0.0f;
        if ((from >= 0) && (from <= half)) { re += in->re[from] * (1.0f - part); im += in->im[from] * (1.0f - part); }
        if ((from >= 1) && (from <= half + 1)) { re -= in->re[from - 1] * part; im -= in->im[from - 1] * part; }
        s.made.re[i] = re * c - im * d;
        s.made.im[i] = re * d + im * c;
      }
      out = &s.made;
    }
