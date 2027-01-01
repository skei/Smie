# a new random value now and then. smooth = 0 jumps, 1 glides all the way to the next. in voices, every note begins the same

module random
group modulation
in param rate = 4 min 0.02 max 50 unit Hz scale log
in param smooth = 0
in param depth = 1 min 0 max 5000
out signal out                      # from -depth to depth
state:
    uint32_t seed;
    float from;
    float to;
    float phase;
    float depth;     // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.seed = 987654321u + copy_seed;
    s.phase = 1.0f;
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.depth = depth; s.started = 1; }
sample:
      float t;
      if (s.phase >= 1.0f) {
        s.phase -= 1.0f;
        s.seed ^= s.seed << 13;
        s.seed ^= s.seed >> 17;
        s.seed ^= s.seed << 5;
        s.from = s.to;
        s.to = (float)(s.seed >> 8) * (2.0f / 16777216.0f) - 1.0f;
      }
      t = (smooth > 0.001f) ? s.phase / smooth : 1.0f;
      if (t > 1.0f) t = 1.0f;
      t = t * t * (3.0f - 2.0f * t);
      s.depth += s.speed * (depth - s.depth);
      out = s.depth * (s.from + t * (s.to - s.from));
      s.phase += rate / sr;
