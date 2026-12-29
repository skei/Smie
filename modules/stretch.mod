# stretches what comes in, while it plays, until it is a cloud. it gets later and later, so when it is memory seconds behind, it goes to
# what is played now and begins again. it uses a lot of memory: put it after voices. see also paulstretch, for a file

module stretch
group effects
main stretch hold mix
uses fft clouds
tail memory * 2 + window
in signal left
in signal right = left
in param stretch = 8 min 1 max 1000 scale log
in param window = 0.2 min 0.02 max 0.7 unit s scale log
in param memory = 2 min 0.1 max 10 unit s scale log
in param hold = 0 min 0 max 1 face switch                   # listens to nothing new
in param wide = 0.5
in param mix = 1
out signal left_out
out signal right_out
state:
    clouds c;
    float left[524288], right[524288];
    uint32_t pos;
    double back;                                            // how many samples behind
    uint32_t from;
init:
    clouds_start(&s.c);
sample:
    enum { mask = 524287 };
    float most = fminf(memory * sr,(float)(mask - clouds_most * 2));
    if (hold < 0.5f) {
      s.left[s.pos & mask] = left;
      s.right[s.pos & mask] = right;
      s.pos += 1u;
    }
    s.c.wide = wide;
    int what = clouds_next(&s.c,window,sr);
    if (what == clouds_begin) {
      float half = 0.5f * (float)s.c.size;
      s.back += (double)half * ((hold < 0.5f ? 1.0 : 0.0) - 1.0 / stretch);
      if (s.back > most) s.back = 0.0;
      if (s.back < 0.0) s.back = (hold < 0.5f) ? 0.0 : most;
      s.from = s.pos - (uint32_t)s.back - (uint32_t)s.c.size;
    }
    if (what == clouds_fill) {
      for (int i=s.c.from; i<s.c.until; i++) {
        s.c.re[i] = s.left[(s.from + (uint32_t)i) & mask];
        s.c.im[i] = s.right[(s.from + (uint32_t)i) & mask];
      }
    }
    left_out = left + mix * (clouds_left(&s.c) - left);
    right_out = right + mix * (clouds_right(&s.c) - right);
