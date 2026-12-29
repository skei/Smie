# one wave that can be anything between saw (0), square (1), triangle (2) and sine (3). from sa_mael in SA_Toolkit2

module morph
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in param shape = 0 min 0 max 3 smooth 0.01
in param width = 0.5 min 0.02 max 0.98 smooth 0.01          # of the square. it does nothing to saw and sine
in signal fm                                                # added to the frequency, in Hz
in signal pm                                                # moves the wave, 1 is once around
out signal out
include:
static float morph_blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}
static float morph_saw(float t, float dt) {
  t -= floorf(t);
  return 2.0f * t - 1.0f - ((dt > 0.0f) ? morph_blep(t,dt) : 0.0f);
}
state:
    float phase;
    float sum;       // the square, added up, is a triangle
init:
    s.sum = -0.25f;  // where the triangle is when the wave begins
sample:
      float dt = (freq + fm) / sr;
      float size = fminf(fabsf(dt),0.49f);                  // backwards is also possible
      float t = s.phase + pm;
      float square = fminf(shape,1.0f);
      float triangle = fminf(fmaxf(shape - 1.0f,0.0f),1.0f);
      float round = fminf(fmaxf(shape - 2.0f,0.0f),1.0f);
      out = morph_saw(t + 0.5f,size) - square * morph_saw(t + 0.5f + width,size);
      s.sum += size * (out - s.sum);
      out += triangle * (4.0f * s.sum - out);
      out += round * (sinf(6.2831853f * (t - floorf(t))) - out);
      s.phase += dt;
      s.phase -= floorf(s.phase);
