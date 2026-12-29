# moves holes through the sound, slowly up and down

module phaser
group effects
main rate mix
in signal in
in param rate = 0.3 min 0.01 max 10 unit Hz scale log
in param low = 300 min 50 max 2000 unit Hz scale log        # where the holes move
in param high = 3000 min 500 max 12000 unit Hz scale log
in param feedback = 0.4 min -0.95 max 0.95
in param mix = 0.5
out signal out
state:
    float z[6];
    float phase;
    float last;
    float mix;       // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.mix = mix; s.started = 1; }
sample:
      float wave = 0.5f - 0.5f * cosf(6.2831853f * s.phase);
      float f = low * powf(high / low,wave);
      float g, a, x;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      a = (g - 1.0f) / (g + 1.0f);
      x = in + feedback * tanhf(s.last);
      for (int i=0; i<6; i++) {
        float y = a * x + s.z[i];
        s.z[i] = x - a * y;
        x = y;
      }
      s.last = x;
      s.mix += s.speed * (mix - s.mix);
      out = in + s.mix * (x - in);
      s.phase += rate / sr;
      if (s.phase >= 1.0f) s.phase -= 1.0f;
