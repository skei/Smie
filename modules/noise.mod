# white noise

module noise
group sources
out signal out
state:
    uint32_t seed;
init:
    s.seed = 123456789u + copy_seed;
sample:
      s.seed ^= s.seed << 13;
      s.seed ^= s.seed >> 17;
      s.seed ^= s.seed << 5;
      out = (float)(s.seed >> 8) * (2.0f / 16777216.0f) - 1.0f;
