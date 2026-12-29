# up to 1 second (less at sample rates above 65 kHz).
# can be used in a loop: the output does not depend on the input of the same sample

module delay
group effects
tail time
in signal in
in param time = 0.25 min 0.001 max 1 unit s
out signal out
state:
    float buffer[65536];
    float samples;
    float speed;
    int started;
    uint32_t pos;
init:
    s.speed = 1.0f - expf(-1.0f / (0.05f * sr));
early:
      float target = time * sr;
      uint32_t whole;
      float part, a, b;
      if (target < 1.0f) target = 1.0f;
      if (target > 65534.0f) target = 65534.0f;
      if (!s.started) { s.samples = target; s.started = 1; }
      s.samples += s.speed * (target - s.samples);
      whole = (uint32_t)s.samples;
      part = s.samples - (float)whole;
      a = s.buffer[(s.pos - whole) & 65535u];
      b = s.buffer[(s.pos - whole - 1u) & 65535u];
      out = a + part * (b - a);
sample:
      s.buffer[s.pos & 65535u] = in;
      s.pos += 1u;
