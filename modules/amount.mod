# how much something should change something else, like an envelope and the cutoff of a filter.
# (use gain for the volume)

module amount
group modulation
in signal in
in param amount = 1000 min -10000 max 10000
out signal out
state:
    float smooth;    // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = amount; s.started = 1; }
sample:
    s.smooth += s.speed * (amount - s.smooth);
    out = in * s.smooth;
