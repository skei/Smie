# makes the sound rough and digital, with fewer steps up and down (bits), and in time (rate)

module crush
group effects
in signal in
in param bits = 8 min 1 max 16
in param rate = 12000 min 200 max 48000 unit Hz scale log
out signal out
state:
    float held;
    float phase;
    float steps;
block:
    s.steps = powf(2.0f,bits - 1.0f);
sample:
      s.phase += rate / sr;
      if (s.phase >= 1.0f) {
        s.phase -= floorf(s.phase);
        s.held = floorf(in * s.steps + 0.5f) / s.steps;
      }
      out = s.held;
