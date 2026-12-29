# a value that moves: draws where it has been. for envelopes, lfos, and everything else that changes.
# after notes each note has its own, so it begins again with every key. history.mod goes on

module chart
group look
in signal in
in param low = 0 min -20000 max 20000 face number       # at the bottom
in param high = 1 min -20000 max 20000 face number      # at the top
in param time = 4 min 0.5 max 60 unit s scale log       # from left to right
out signal out            # the same as in
size 240 100
state:
    float least[512];     // each point is the least and the most of many samples
    float most[512];
    float min_value;
    float max_value;
    float last;
    float count;
    uint32_t pos;
    int started;
sample:
    if (!s.started) {
      for (int i=0; i<512; i++) s.least[i] = s.most[i] = in;
      s.min_value = s.max_value = in;
      s.started = 1;
    }
    if (in < s.min_value) s.min_value = in;
    if (in > s.max_value) s.max_value = in;
    s.count += 1.0f;
    if (s.count >= time * sr / 500.0f) {
      s.least[s.pos & 511u] = s.min_value;
      s.most[s.pos & 511u] = s.max_value;
      s.pos += 1u;
      s.count = 0.0f;
      s.min_value = s.max_value = in;
    }
    s.last = in;
    out = in;
gfx:
    float range = (high - low != 0.0f) ? high - low : 1.0f;
    uint32_t start = s.pos - 500u;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_dim,0.2f);
    gfx_width(1);
    for (int i=1; i<4; i++) gfx_line(0,gfx_h * 0.25f * (float)i,gfx_w,gfx_h * 0.25f * (float)i);
    gfx_begin();
    for (uint32_t i=0; i<500u; i++) {
      float x = gfx_w * (float)i / 499.0f;
      gfx_to(x,gfx_h * (0.97f - 0.94f * (s.least[(start + i) & 511u] - low) / range));
      gfx_to(x,gfx_h * (0.97f - 0.94f * (s.most[(start + i) & 511u] - low) / range));
    }
    gfx_theme(gfx_second,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
    gfx_theme(gfx_bright,1.0f);
    gfx_number(gfx_w - 6.0f,14,11,1,s.last,(fabsf(range) < 20.0f) ? 2 : 0);
