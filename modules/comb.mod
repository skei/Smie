# a very short echo, so short that it is heard as a tone. feedback below 0 sounds hollow, an octave lower

module comb
group filters
tail 3.0f / (-log10f(fabsf(feedback)) * freq)        # until it is 60 dB softer
in signal in
in param freq = 220 min 20 max 5000 unit Hz scale log       # the tone
in param feedback = 0.8 min -0.99 max 0.99
in param damping = 0.2 min 0 max 0.95                       # takes the high part away each time around
out signal out
state:
    float buffer[16384];
    float last;
    float samples;   // these follow the knobs in about 5 ms, so they don't click
    float feedback;
    uint32_t pos;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.samples = sr / freq; s.feedback = feedback; s.started = 1; }
sample:
      float target = sr / freq - 1.0f;
      float part, a, b;
      uint32_t whole;
      if (target < 1.0f) target = 1.0f;
      if (target > 16000.0f) target = 16000.0f;
      s.samples += s.speed * (target - s.samples);
      s.feedback += s.speed * (feedback - s.feedback);
      whole = (uint32_t)s.samples;
      part = s.samples - (float)whole;
      a = s.buffer[(s.pos - whole) & 16383u];
      b = s.buffer[(s.pos - whole - 1u) & 16383u];
      s.last += (1.0f - damping) * (a + part * (b - a) - s.last);
      out = in + s.feedback * s.last;
      s.buffer[s.pos & 16383u] = out;
      s.pos += 1u;
