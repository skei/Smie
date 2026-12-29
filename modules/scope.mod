# shows the wave. it waits until the wave goes up through 0, so it stands still

module scope
group look
in signal in
in param time = 20 min 1 max 200 unit ms scale log      # from left to right
in param zoom = 1 min 0.1 max 20 scale log
out signal out            # the same as in
size 240 100
state:
    float buffer[16384];
    uint32_t pos;
    uint32_t step;        // a long time: not all samples are kept
    uint32_t wait;
block:
    s.step = 1u + (uint32_t)(time * 0.001f * sr / 8000.0f);
sample:
    if (s.wait == 0u) { s.buffer[s.pos++ & 16383u] = in; s.wait = s.step; }
    s.wait--;
    out = in;
gfx:
    uint32_t length = (uint32_t)(time * 0.001f * sr / (float)(s.step ? s.step : 1u));
    uint32_t start = s.pos - length - 2u;
    int points = (int)gfx_w;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_dim,0.3f);
    gfx_width(1);
    gfx_line(0,gfx_h * 0.5f,gfx_w,gfx_h * 0.5f);
    for (uint32_t i=0; i<length && i<8000u; i++) {      // look for a place where it goes up
      if ((s.buffer[(start - i - 1u) & 16383u] < 0.0f) && (s.buffer[(start - i) & 16383u] >= 0.0f)) { start -= i; break; }
    }
    gfx_begin();
    for (int i=0; i<=points; i++) {
      float where = (float)length * (float)i / (float)points;
      uint32_t whole = (uint32_t)where;
      float a = s.buffer[(start + whole) & 16383u];
      float b = s.buffer[(start + whole + 1u) & 16383u];
      float y = (a + (where - (float)whole) * (b - a)) * zoom;
      if (y > 1.0f) y = 1.0f;
      if (y < -1.0f) y = -1.0f;
      gfx_to((float)i,gfx_h * (0.5f - 0.47f * y));
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
