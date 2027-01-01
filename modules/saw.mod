# saw wave, with polyblep to reduce aliasing

module saw
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in signal fm              # added to the frequency, in Hz
out signal out
include:
static float saw_blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}
state:
    float phase;
init:
    s.phase = copy_start;
sample:
      float dt = fabsf(freq + fm) / sr;
      if (dt > 0.5f) dt = 0.5f;
      out = 2.0f * s.phase - 1.0f;
      if (dt > 0.0f) out -= saw_blep(s.phase,dt);
      s.phase += dt;
      if (s.phase >= 1.0f) s.phase -= 1.0f;
