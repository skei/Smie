# a square wave, or narrower. width changes the tone, and pwm can move it, from an lfo with a small depth

module pulse
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in param width = 0.5 min 0.05 max 0.95
in signal fm              # added to the frequency, in Hz
in signal pwm             # added to the width
out signal out
include:
static float pulse_blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}
state:
    float phase;
    float smooth;    // follows the width in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.phase = copy_start;
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = width; s.started = 1; }
sample:
      float dt = fabsf(freq + fm) / sr;
      float w, t;
      if (dt > 0.5f) dt = 0.5f;
      s.smooth += s.speed * (width - s.smooth);
      w = s.smooth + pwm;
      if (w < 0.05f) w = 0.05f;
      if (w > 0.95f) w = 0.95f;
      t = s.phase - w;
      if (t < 0.0f) t += 1.0f;
      out = (s.phase < w) ? 1.0f : -1.0f;
      if (dt > 0.0f) out += pulse_blep(s.phase,dt) - pulse_blep(t,dt);
      out -= 2.0f * w - 1.0f;                     // so the middle is 0 for all widths
      s.phase += dt;
      if (s.phase >= 1.0f) s.phase -= 1.0f;
