# large, soft pads. each overtone isn't one tone but a little cloud of them, wide or narrow, so it sounds like many players.
# after the idea in padsynth, by Paul Nasca, but calculated all the time, so everything can be changed while it plays

module padsynth
group sources
main width bright
uses fft clouds
tail 0.7
in signal gate = 1                                          # begins again when it opens. use an envelope after it
in param freq = 220 min 10 max 10000 unit Hz scale log
in param width = 40 min 1 max 1200 unit ct scale log        # how wide each overtone is
in param grow = 1 min 0 max 2                               # how much wider the high ones are, in Hz: 0 = the same, 1 = as wide in cents
in param bright = 0.5
in param even = 1                                           # how loud every second overtone is. 0 is hollow
in param bell = 0                                           # the overtones move away from each other
in param wide = 1
out signal left
out signal right
state:
    clouds c;
    float hz, bins, fall, spread, curve, every;                    // the same for a whole cloud
    float power;
    int counted, first;                                    // overtones
    int was_open;
init:
    s.c.is_made = 1;
    clouds_start(&s.c);
sample:
    int is_open = (gate > 0.5f);
    if (is_open && !s.was_open) clouds_start(&s.c);
    s.was_open = is_open;
    s.c.wide = wide;
    int what = clouds_next(&s.c,0.7f,sr);
    if (what == clouds_begin) {
      s.hz = freq;
      s.bins = (float)s.c.size / sr;
      s.fall = 3.0f - 2.7f * bright;
      s.spread = powf(2.0f,width / 1200.0f) - 1.0f;
      s.curve = grow;
      s.every = even;
      s.power = 0.0f;
      s.counted = s.first = 1;
    }
    if (what == clouds_fill) {                              // the overtones that reach into this part
      float from = (float)s.c.from, until = (float)s.c.until;
      int last = (until > 0.5f * (float)s.c.size);
      int most = 4000 * (s.c.until - s.c.from) / s.c.size + 1;
      for (int i=0; (last || (i < most)) && (s.counted < 2000) && (s.hz * (float)s.counted < 0.45f * sr); i++, s.counted++) {
        float level = powf((float)s.counted,-s.fall) * ((s.counted & 1) ? 1.0f : s.every);
        s.power += level * level;                           // as loud, whatever the overtones are. some of them each time
      }
      if (last) s.c.volume = 0.5f / sqrtf(s.power + 1e-9f);
      for (int n=s.first; n<2000; n++) {
        float tone = (float)n * sqrtf(1.0f + fmaxf(bell,0.0f) * 0.01f * (float)(n * n - 1));
        float at = s.hz * tone * s.bins;
        float size = fmaxf(0.5f * s.spread * s.hz * powf(tone,s.curve) * s.bins,0.6f);
        if (at > 0.45f * (float)s.c.size) break;
        if (at + 3.0f * size < from) { s.first = n + 1; continue; }     // and not in the next parts either
        if (at - 3.0f * size > until) { if (size * 3.0f < at * 0.5f) break; continue; }
        float level = powf((float)n,-s.fall) * ((n & 1) ? 1.0f : s.every);
        int a = (int)fmaxf(at - 3.0f * size,from), b = (int)fminf(at + 3.0f * size + 1.0f,until);
        float d = 1.0f / size, x = ((float)a - at) * d;     // a bell curve, where each step is only multiplied with the one before
        float power = level * level * d / 1.7724539f * expf(-x * x);
        float next = expf(-2.0f * x * d - d * d), more = expf(-2.0f * d * d);
        for (int i=a; i<b; i++) {
          s.c.level[i] += power;
          power *= next;
          next *= more;
        }
      }
      for (int i=s.c.from; i<s.c.until; i++) s.c.level[i] = sqrtf(s.c.level[i]);
    }
    left = clouds_left(&s.c);
    right = clouds_right(&s.c);
