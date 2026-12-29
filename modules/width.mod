# makes the sound wider, or narrower. 0 is the same in both ears, 1 is as it was

module width
group mixing
in signal left
in signal right
in param width = 1 min 0 max 3
out signal left_out
out signal right_out
state:
    float smooth;    // follows the knob in about 5 ms, so it doesn't click
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = width; s.started = 1; }
sample:
      float middle = 0.5f * (left + right);
      float side = 0.5f * (left - right);
      s.smooth += s.speed * (width - s.smooth);
      left_out = middle + side * s.smooth;
      right_out = middle - side * s.smooth;
