# one short click each time the gate opens. for things that ring, like resonator

module trigger
group modulation
in signal gate
in param length = 1 min 0.05 max 50 unit ms scale log
in param level = 1
out signal out
state:
    float left;      // samples
    int was_open;
sample:
      if ((gate > 0.5f) && !s.was_open) s.left = fmaxf(length * 0.001f * sr,1.0f);
      s.was_open = (gate > 0.5f);
      out = 0.0f;
      if (s.left > 0.0f) { out = (s.left < 1.0f) ? level * s.left : level; s.left -= 1.0f; }
