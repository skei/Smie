# one filter that can be seven kinds: choose it from the list. it glides from one kind to another, so changing it doesn't click

module multi_filter
group filters
main kind cutoff resonance
in signal left
in signal right = left
in param kind = 0 min 0 max 6 show low/steep-low/band/high/steep-high/notch/peak   # low lets the low part through. the steep ones take away twice as much
in param cutoff = 1000 min 20 max 18000 unit Hz scale log
in param resonance = 0.3 min 0 max 0.98                               # for band, notch and peak: how narrow it is
in signal mod                                                         # how many octaves to move the cutoff
out signal left_out
out signal right_out
state:
    float memory[2][2][2];     // side, filter, and the two parts of it
    float mix[2][3];           // for each filter: how much of what comes in, of the band and of the low part that goes out
    float want[2][3];
    float k[2];                // the resonance, the other way around
    float want_k[2];
    float freq;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    const int which = (int)(kind + 0.5f), is_steep = (which == 1) || (which == 4);
    const float open = 1.0f - resonance;
    memset(s.want,0,sizeof(s.want));
    s.want_k[0] = is_steep ? 1.848f : 1.4142f * open;                 // without resonance they are flat until the cutoff
    s.want_k[1] = is_steep ? 0.765f * open : 1.4142f;
    if (which == 2 || which >= 5) s.want_k[0] = 0.05f + 1.95f * open;
    s.want[1][0] = 1.0f;                                              // the second one does nothing
    for (int i=0; i<=is_steep; i++) {
      float* to = s.want[i];
      const float narrow = s.want_k[i];
      to[0] = (which >= 3) ? 1.0f : 0.0f;
      if (which <= 1) to[2] = 1.0f;
      if (which == 2) to[1] = narrow;
      if ((which == 3) || (which == 4)) { to[1] = -narrow; to[2] = -1.0f; }
      if (which == 5) to[1] = -narrow;
      if (which == 6) to[1] = 3.0f * narrow;                          // 12 dB louder
    }
    if (!s.started) {
      memcpy(s.mix,s.want,sizeof(s.mix));
      memcpy(s.k,s.want_k,sizeof(s.k));
      s.freq = cutoff;
      s.started = 1;
    }
sample:
    float sound[2] = { left, right };
    s.freq += s.speed * (cutoff - s.freq);
    const float hz = fminf(fmaxf((mod != 0.0f) ? s.freq * exp2f(mod) : s.freq,10.0f),0.45f * sr);
    const float g = tanf(3.14159265f * hz / sr);
    for (int i=0; i<2; i++) {
      s.k[i] += s.speed * (s.want_k[i] - s.k[i]);
      for (int j=0; j<3; j++) s.mix[i][j] += s.speed * (s.want[i][j] - s.mix[i][j]);
      const float a = 1.0f / (1.0f + g * (g + s.k[i]));
      for (int side=0; side<2; side++) {
        float* z = s.memory[side][i];
        const float over = sound[side] - z[1];
        const float band = a * (z[0] + g * over);
        const float bottom = z[1] + g * band;
        z[0] = 2.0f * band - z[0];
        z[1] = 2.0f * bottom - z[1];
        sound[side] = s.mix[i][0] * sound[side] + s.mix[i][1] * band + s.mix[i][2] * bottom;
      }
    }
    left_out = sound[0];
    right_out = sound[1];
