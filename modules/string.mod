# a string. each time the gate opens it is plucked, or put your own sound in. ring is how long it is heard

module string
group sources
tail ring
in signal gate
in signal in              # goes into the string too, for example from a noise
in param freq = 110 min 20 max 5000 unit Hz scale log
in param ring = 3 min 0.05 max 30 unit s scale log          # until it is 60 dB softer
in param bright = 0.6                                       # how much of the high part is left each time around
in param pluck = 1
out signal out
state:
    float buffer[16384];
    uint32_t pos;
    uint32_t seed;
    float burst;     // samples left of the noise
    float last;
    float all_in;    // the tuning, a delay smaller than one sample
    float all_out;
    int was_open;
init:
    s.seed = 123456789u + copy_seed;
sample:
      float period = sr / freq;
      float damp = 0.5f * (1.0f - bright);                  // 0 to 0.5: this much of the sample before
      float keep = powf(0.001f,1.0f / (freq * ring));
      float wait, part, a, x, noise = 0.0f;
      uint32_t whole;
      if (period < 4.0f) period = 4.0f;
      if (period > 16000.0f) period = 16000.0f;
      if ((gate > 0.5f) && !s.was_open) s.burst = period;
      s.was_open = (gate > 0.5f);
      if (s.burst > 0.0f) {
        s.seed ^= s.seed << 13;
        s.seed ^= s.seed >> 17;
        s.seed ^= s.seed << 5;
        noise = pluck * ((float)(s.seed >> 8) * (2.0f / 16777216.0f) - 1.0f);
        s.burst -= 1.0f;
      }
      wait = period - damp - 0.5f;
      whole = (uint32_t)wait;
      part = wait - (float)whole + 0.5f;                    // 0.5 to 1.5, where the allpass is best
      a = (1.0f - part) / (1.0f + part);
      x = s.buffer[(s.pos - whole) & 16383u];
      s.all_out = a * (x - s.all_out) + s.all_in;
      s.all_in = x;
      x = keep * ((1.0f - damp) * s.all_out + damp * s.last);
      s.last = s.all_out;
      out = x + noise + in;
      s.buffer[s.pos & 16383u] = out;
      s.pos += 1u;
