# from one sound to another: 0 is only a, and 1 is only b. for dry and wet, or two waves

module blend
group mixing
in signal a
in signal b
in param blend = 0.5
out signal out
state:
    float smooth;    // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = blend; s.started = 1; }
sample:
      s.smooth += s.speed * (blend - s.smooth);
      out = a + s.smooth * (b - a);
