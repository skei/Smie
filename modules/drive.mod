# makes the sound warmer or dirtier, by pressing it together

module drive
group effects
in signal in
in param drive = 2 min 1 max 50
out signal out
state:
    float value;     // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.value = drive; s.started = 1; }
sample:
      s.value += s.speed * (drive - s.value);
      out = tanhf(in * s.value);
