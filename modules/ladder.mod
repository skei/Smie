# a warm lowpass filter, 24 dB per octave, like in old synths. it whistles by itself when resonance is near 1

module ladder
group filters
in signal in
in param cutoff = 1000 min 20 max 18000 unit Hz scale log
in param resonance = 0.3
in param drive = 1 min 0.25 max 8 scale log     # how hard it is pushed
in signal mod             # added to the cutoff, in Hz
out signal out
state:
    float z[4];
    float cutoff;    // these follow the knobs in about 5 ms, so they don't click
    float feedback;
    float drive;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.cutoff = cutoff; s.feedback = 4.4f * resonance; s.drive = drive; s.started = 1; }
sample:
      float f, g, a, b, x, old;
      s.cutoff += s.speed * (cutoff - s.cutoff);
      s.feedback += s.speed * (4.4f * resonance - s.feedback);
      s.drive += s.speed * (drive - s.drive);
      f = s.cutoff + mod;
      if (f < 10.0f) f = 10.0f;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      b = 1.0f / (1.0f + g);
      a = g * b;
      old = b * (((s.z[0] * a + s.z[1]) * a + s.z[2]) * a + s.z[3]);                 // what comes back from the end
      x = in * s.drive * (1.0f + 0.5f * s.feedback);                                 // else the bass disappears with resonance
      x = tanhf((x - s.feedback * old) / (1.0f + s.feedback * a * a * a * a));
      for (int i=0; i<4; i++) {
        float v = a * (x - s.z[i]);
        x = v + s.z[i];
        s.z[i] = x + v;
      }
      out = x;
