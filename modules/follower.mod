# how loud the sound is, as a wave for modulation. turn a filter with a drum

module follower
group analysis
tail release * 0.007f
in signal in
in param attack = 5 min 0.1 max 200 unit ms scale log
in param release = 100 min 1 max 2000 unit ms scale log
in param amount = 1 min 0 max 5000
out signal out
meter value
state:
    float value;
    float up;
    float down;
block:
    s.up = 1.0f - expf(-1.0f / (attack * 0.001f * sr));
    s.down = 1.0f - expf(-1.0f / (release * 0.001f * sr));
sample:
      float x = fabsf(in);
      s.value += ((x > s.value) ? s.up : s.down) * (x - s.value);
      out = s.value * amount;
