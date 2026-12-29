# folds the tops of the wave down again, for metallic and bright sounds. best with a sine or a triangle

module fold
group effects
in signal in
in param amount = 2 min 1 max 20 scale log
in signal mod = 1         # multiplied with the amount. an envelope fits here
in param offset = 0 min -1 max 1
out signal out
state:
    float amount;    // these follow the knobs in about 5 ms, so they don't click
    float offset;
    float last_x;
    float last_f;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.amount = amount; s.offset = offset; s.started = 1; }
sample:
      /* sin, as the average between two samples, which gives less aliasing */
      float x, f;
      s.amount += s.speed * (amount - s.amount);
      s.offset += s.speed * (offset - s.offset);
      x = 1.57079633f * (in * s.amount * mod + s.offset);
      f = -cosf(x);
      out = (fabsf(x - s.last_x) > 0.01f) ? (f - s.last_f) / (x - s.last_x) : sinf(0.5f * (x + s.last_x));
      s.last_x = x;
      s.last_f = f;
