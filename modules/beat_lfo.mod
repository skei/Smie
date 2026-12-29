# slow waves in time with the song. shape: 0 sine, 1 triangle, 2 saw, 3 square. between them is a mix

module beat_lfo
group tempo
in param beats = 4 min 0.0625 max 64 face number            # how long each wave is. 4 is one bar
in param depth = 1 min 0 max 5000
in param shape = 0 min 0 max 3
in param offset = 0                                         # begins later in the wave
out signal out
include:
static float beat_lfo_shape(int shape, float t) {
  if (shape == 0) return sinf(6.2831853f * t);
  if (shape == 1) return (t < 0.25f) ? 4.0f * t : (t < 0.75f) ? 2.0f - 4.0f * t : 4.0f * t - 4.0f;
  if (shape == 2) return 1.0f - 2.0f * t;
  return (t < 0.5f) ? 1.0f : -1.0f;
}
state:
    float smooth;    // follows the depth in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = depth; s.started = 1; }
sample:
      double where = song_beat / beats + offset;
      float t = (float)(where - floor(where));
      int one = (int)shape;
      float part = shape - (float)one;
      s.smooth += s.speed * (depth - s.smooth);
      out = beat_lfo_shape(one,t);
      if (part > 0.0f) out += part * (beat_lfo_shape(one + 1,t) - out);
      out *= s.smooth;
