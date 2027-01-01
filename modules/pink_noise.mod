# softer noise, with as much in every octave. like rain or wind

module pink_noise
group sources
out signal out
state:
    uint32_t seed;
    float z[3];
init:
    s.seed = 246813579u + copy_seed;
sample:
      /* white noise through filters, by Paul Kellet. exact at 44.1 kHz */
      float white;
      s.seed ^= s.seed << 13;
      s.seed ^= s.seed >> 17;
      s.seed ^= s.seed << 5;
      white = (float)(s.seed >> 8) * (2.0f / 16777216.0f) - 1.0f;
      s.z[0] = 0.99765f * s.z[0] + white * 0.0990460f;
      s.z[1] = 0.96300f * s.z[1] + white * 0.2965164f;
      s.z[2] = 0.57000f * s.z[2] + white * 1.0526913f;
      out = 0.12f * (s.z[0] + s.z[1] + s.z[2] + white * 0.1848f);
