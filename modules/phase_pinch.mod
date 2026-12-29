# makes the middle of the wave fast and the ends slow, or the other way around when amount is below 0. a sine gets a sharp step in
# the middle

module phase_pinch
group phase
size 80 50
in signal phase
in param amount = 0.5 min -1 max 1 smooth 0.01
in signal mod             # added to the amount
out signal out
include:
static inline float phase_pinch(float p, float a) {
  float c, x;
  a = (a > -1.0f) ? ((a < 1.0f) ? a : 1.0f) : -1.0f;
  c = exp2f(-5.0f * a);
  x = (p < 0.5f) ? 2.0f * p : 2.0f - 2.0f * p;
  x = 0.5f * x / (x + (1.0f - x) / c);
  return (p < 0.5f) ? x : 1.0f - x;
}
state:
    float moved;            // the last mod, for the picture
sample:
      s.moved = mod;
      out = phase_pinch(phase - floorf(phase),amount + mod);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_pinch((float)i / 64.0f,amount + s.moved));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
