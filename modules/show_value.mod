# shows a number: what a wire has right now, and the lowest and highest in the last seconds. for finding out what happens

module show_value
group look
voices last
in signal in
in param time = 2 min 0.2 max 20 unit s scale log            # how long the lowest and highest are remembered
out signal out                                               # the same as in
size 130 54
state:
    float low[16], high[16];                                 /* a small piece of the time in each */
    float last;
    float count;
    uint32_t pos;
    int started;
sample:
    if (!s.started) {
      for (int i=0; i<16; i++) s.low[i] = s.high[i] = in;
      s.started = 1;
    }
    const uint32_t now = s.pos & 15u;
    if (in < s.low[now]) s.low[now] = in;
    if (in > s.high[now]) s.high[now] = in;
    s.count += 1.0f;
    if (s.count >= time * sr / 16.0f) {
      s.pos += 1u;
      s.low[s.pos & 15u] = s.high[s.pos & 15u] = in;
      s.count = 0.0f;
    }
    s.last = in;
    out = in;
gfx:
    float low = s.low[0], high = s.high[0];
    for (int i=1; i<16; i++) { low = fminf(low,s.low[i]); high = fmaxf(high,s.high[i]); }
    const float most = fmaxf(fabsf(low),fabsf(high));        // the same number of decimals all the time, so it stands still
    const int decimals = (most >= 1000.0f) ? 0 : (most >= 100.0f) ? 1 : (most >= 10.0f) ? 2 : 3;
    const float large = fminf(gfx_h * 0.5f,gfx_w * 0.2f), small = fminf(gfx_h * 0.22f,gfx_w * 0.09f);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_bright,1.0f);
    gfx_number(gfx_w * 0.5f,gfx_h * 0.52f,large,0,s.last,decimals);
    gfx_theme(gfx_dim,1.0f);
    gfx_number(5,gfx_h - 5.0f,small,-1,low,decimals);
    gfx_number(gfx_w - 5.0f,gfx_h - 5.0f,small,1,high,decimals);
