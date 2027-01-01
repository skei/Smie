# a soft wave, a little brighter than sine. good an octave below the others

module triangle
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in signal fm              # added to the frequency, in Hz
out signal out
include:
/* makes the corners round, so there is less aliasing */
static float triangle_corner(float t, float dt) {
  if (t < dt) { t = 1.0f - t / dt; return t * t * t / 3.0f; }
  if (t > 1.0f - dt) { t = 1.0f - (1.0f - t) / dt; return t * t * t / 3.0f; }
  return 0.0f;
}
state:
    float phase;
init:
    s.phase = copy_start;
sample:
      float dt = fabsf(freq + fm) / sr;
      float half = (s.phase < 0.5f) ? s.phase + 0.5f : s.phase - 0.5f;
      if (dt > 0.5f) dt = 0.5f;
      out = 4.0f * fabsf(s.phase - 0.5f) - 1.0f;
      if (dt > 0.0f) out -= 4.0f * dt * (triangle_corner(s.phase,dt) - triangle_corner(half,dt));
      s.phase += dt;
      if (s.phase >= 1.0f) s.phase -= 1.0f;
