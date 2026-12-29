# a sine with overtones. bright says how loud they are, from a pure sine to something like a saw. never any aliasing

module harmonics
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in param bright = 0.7 min 0 max 0.98
in signal mod             # added to bright
in param step = 1 min 1 max 8 face number show whole        # 2 is every second overtone, like a clarinet
out signal out
state:
    float phase;
    float bright;    // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.bright = bright; s.started = 1; }
sample:
      /* the sum of b^k * sin(phase + k * step * phase), for as many as there is room for */
      float a, b, n, p, d, bn, down;
      s.bright += s.speed * (bright - s.bright);
      b = s.bright + mod;
      if (b < 0.0f) b = 0.0f;
      if (b > 0.98f) b = 0.98f;
      a = floorf(step + 0.5f);
      n = floorf((0.45f * sr / freq - 1.0f) / a);
      if (n < 0.0f) n = 0.0f;
      p = 6.2831853f * s.phase;
      d = p * a;
      bn = powf(b,n + 1.0f);
      down = 1.0f + b * b - 2.0f * b * cosf(d);
      out = (sinf(p) - b * sinf(p - d) - bn * (sinf(p + (n + 1.0f) * d) - b * sinf(p + n * d))) / down;
      out *= sqrtf(1.0f - b * b);                           // about the same loudness everywhere
      s.phase += freq / sr;
      s.phase -= floorf(s.phase);
