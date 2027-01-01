# two sines, where one bends the other. small whole numbers in ratio sound like strings and organs, others like bells

module fm
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in param ratio = 2 min 0.25 max 16                          # how fast the other sine is
in param amount = 1.5 min 0 max 10                          # how bright
in signal mod = 1         # multiplied with the amount, 1 if nothing is connected. an envelope fits here
in param feedback = 0
out signal out
state:
    float phase;
    float other;
    float last;
    float amount;    // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.phase = copy_start;
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.amount = amount; s.started = 1; }
sample:
      s.amount += s.speed * (amount - s.amount);
      s.last = sinf(6.2831853f * s.other + 1.5f * feedback * s.last);
      out = sinf(6.2831853f * s.phase + s.amount * mod * s.last);
      s.phase += freq / sr;
      s.other += freq * ratio / sr;
      s.phase -= floorf(s.phase);
      s.other -= floorf(s.other);
