# how loud, in dB, for both sides at once. all the way down is silence

module volume
group mixing
in signal left
in signal right = left
in param level = 0 min -60 max 12 unit dB
out signal left_out
out signal right_out
state:
    float smooth;    // follows the knob in about 10 ms, so it doesn't click
    float want;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
block:
    s.want = (level <= -60.0f) ? 0.0f : powf(10.0f,level * 0.05f);
    if (!s.started) { s.smooth = s.want; s.started = 1; }
sample:
      s.smooth += s.speed * (s.want - s.smooth);
      left_out = left * s.smooth;
      right_out = right * s.smooth;
