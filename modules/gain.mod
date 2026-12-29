# the knob is smoothed (about 10 ms), so it doesn't click

module gain
group mixing
in signal in
in param gain = 0.5 min 0 max 2
out signal out
state:
    float value;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
block:
    if (!s.started) { s.value = gain; s.started = 1; }
sample:
      s.value += s.speed * (gain - s.value);
      out = in * s.value;
