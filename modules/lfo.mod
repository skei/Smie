# slow waves, for modulation. shape: 0 sine, 1 triangle, 2 saw, 3 square. between them is a mix

module lfo
group modulation
in param rate = 1 min 0.01 max 20 unit Hz scale log
in param depth = 1 min 0 max 5000
in param shape = 0 min 0 max 3
out signal out
include:
static float lfo_shape(int shape, float t) {
  if (shape == 0) return sinf(6.2831853f * t);
  if (shape == 1) return (t < 0.25f) ? 4.0f * t : (t < 0.75f) ? 2.0f - 4.0f * t : 4.0f * t - 4.0f;
  if (shape == 2) return 1.0f - 2.0f * t;
  return (t < 0.5f) ? 1.0f : -1.0f;
}
state:
    float phase;
    float smooth;    // follows the depth in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.phase = copy_start;
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = depth; s.started = 1; }
sample:
      s.smooth += s.speed * (depth - s.smooth);
      int one = (int)shape;
      float part = shape - (float)one;
      out = lfo_shape(one,s.phase);
      if (part > 0.0f) out += part * (lfo_shape(one + 1,s.phase) - out);
      out *= s.smooth;
      s.phase += rate / sr;
      if (s.phase >= 1.0f) s.phase -= 1.0f;
