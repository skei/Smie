# a very short delay that whistles at a frequency. send a short noise into it, and it is a string or a pipe. from sa_mael in SA_Toolkit2.
# can be used in a loop, so two of them can feed each other

module tuned_delay
group filters
main ring push
tail (powf(ring,0.0625f) * (1.0f + push) < 0.9999f) ? -3.0f / (log10f(powf(ring,0.0625f) * (1.0f + push)) * freq) : 1e9f
in signal in
in param freq = 220 min 20 max 10000 unit Hz scale log
in param ring = 0.7                                         # how long it is heard. at 1 it never stops
in param damping = 0.3 smooth 0.01                          # takes away the high part, a little more each time around
in param push = 0 min 0 max 1 smooth 0.01                   # makes it stronger each time around, until it bites
in param drum = 0                                           # turns some of it upside down. at 0.5 it is only noise
out signal out
state:
    float buffer[8192];
    uint32_t pos;
    float length;    // in samples
    float keep;      // how much is left after one time around
    float want_length;
    float want_keep;
    float last;      // what came out
    float speed;
    float low;
    float offset;    // what doesn't move. it is taken away, or push would make it grow
    float slow;
    uint32_t seed;
    int started;
init:
    s.seed = 123456789u + copy_seed;
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    float f = fminf(freq,0.3f * sr);                         // from another module it can be anything
    float w = 6.2831853f * f / sr;
    float b = 0.95f * damping;
    s.want_length = sr / f - (atan2f(b * sinf(w),1.0f - b * cosf(w)) - 0.02f) / w;    // the two filters move it a little
    s.slow = 0.02f * w;
    s.want_length = fminf(fmaxf(s.want_length,3.0f),8000.0f);
    s.want_keep = powf(ring,1.0f / 16.0f);
    if (!s.started) { s.length = s.want_length; s.keep = s.want_keep; s.started = 1; }
early:
      float x, y0, y1, y2, y3, c1, c2, c3;
      uint32_t at;
      s.length += s.speed * (s.want_length - s.length);
      s.keep += s.speed * (s.want_keep - s.keep);
      at = (uint32_t)s.length;
      x = 1.0f - (s.length - (float)at);                    // between two samples, looking at four of them
      at = s.pos - at - 1u;
      y0 = s.buffer[(at - 1u) & 8191u];
      y1 = s.buffer[at & 8191u];
      y2 = s.buffer[(at + 1u) & 8191u];
      y3 = s.buffer[(at + 2u) & 8191u];
      c1 = 0.5f * (y2 - y0);
      c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
      c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
      out = ((c3 * x + c2) * x + c1) * x + y1;
      s.last = out;
sample:
      float back = s.last * s.keep * (1.0f + push);
      s.seed ^= s.seed << 13;
      s.seed ^= s.seed >> 17;
      s.seed ^= s.seed << 5;
      if ((float)(s.seed >> 8) * (1.0f / 16777216.0f) < drum) back = -back;
      back = fminf(fmaxf(back,-1.0f),1.0f) - s.offset;
      s.offset += s.slow * back;
      s.low += (1.0f - 0.95f * damping) * (back - s.low);
      s.buffer[s.pos & 8191u] = fminf(fmaxf(in + s.low,-2.0f),2.0f);      // in a loop with others, it could grow forever
      s.pos += 1u;
