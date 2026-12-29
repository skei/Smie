# takes away one frequency, for example hum at 50 Hz

module notch
group filters
in signal in
in param freq = 1000 min 20 max 18000 unit Hz scale log
in param width = 0.5 min 0.02 max 4 scale log               # in octaves
in signal mod             # added to the frequency, in Hz
out signal out
state:
    float ic1;
    float ic2;
    float freq;      // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.freq = freq; s.started = 1; }
sample:
      float f, g, k, v1, v2, v3;
      s.freq += s.speed * (freq - s.freq);
      f = s.freq + mod;
      if (f < 10.0f) f = 10.0f;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      k = 2.0f * sinhf(0.34657359f * width);
      v3 = in - s.ic2;
      v1 = (s.ic1 + g * v3) / (1.0f + g * (g + k));
      v2 = s.ic2 + g * v1;
      s.ic1 = 2.0f * v1 - s.ic1;
      s.ic2 = 2.0f * v2 - s.ic2;
      out = in - k * v1;
