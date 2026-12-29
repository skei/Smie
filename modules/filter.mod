# takes away the high, or the low, part of the sound. a state variable filter, 12 dB per octave
# (topology-preserving, stays stable up to nyquist)

module filter
group filters
in signal in
in param cutoff = 1000 min 20 max 18000 unit Hz scale log
in param resonance = 0.3 min 0 max 0.98
in signal mod             # added to the cutoff, in Hz
out signal low
out signal band
out signal high
state:
    float ic1;
    float ic2;
    float smooth;    // follows the cutoff in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = cutoff; s.started = 1; }
sample:
      float f;
      float g, k, a1, v1, v2, v3;
      s.smooth += s.speed * (cutoff - s.smooth);
      f = s.smooth + mod;
      if (f < 10.0f) f = 10.0f;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      k = 2.0f - 2.0f * resonance;
      a1 = 1.0f / (1.0f + g * (g + k));
      v3 = in - s.ic2;
      v1 = a1 * (s.ic1 + g * v3);
      v2 = s.ic2 + g * v1;
      s.ic1 = 2.0f * v1 - s.ic1;
      s.ic2 = 2.0f * v2 - s.ic2;
      low = v2;
      band = v1;
      high = in - k * v1 - v2;
