# moves the parts of the sound a little in time, but doesn't change how loud they are. mix it with the sound to hear it,
# or put several after each other

module allpass
group filters
in signal in
in param freq = 500 min 20 max 18000 unit Hz scale log      # half way around, 90 degrees
in signal mod             # added to the frequency, in Hz
out signal out
state:
    float z;
    float freq;      // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.freq = freq; s.started = 1; }
sample:
      float f, g, a;
      s.freq += s.speed * (freq - s.freq);
      f = s.freq + mod;
      if (f < 5.0f) f = 5.0f;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      a = (g - 1.0f) / (g + 1.0f);
      out = a * in + s.z;
      s.z = in - a * out;
