# bends the phase softly: fast first and slow last, or the other way around when amount is below 0. a sine becomes more like a saw

module phase_curve
group phase
size 80 50
in signal phase
in param amount = 0.5 min -1 max 1 smooth 0.01
in signal mod             # added to the amount
out signal out
include:
static inline float phase_curve(float p, float a) {
  float c;
  a = (a > -1.0f) ? ((a < 1.0f) ? a : 1.0f) : -1.0f;
  c = exp2f(-5.0f * a);
  return p / (p + (1.0f - p) * c);
}
state:
    float moved;            // the last mod, for the picture
sample:
      s.moved = mod;
      out = phase_curve(phase - floorf(phase),amount + mod);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_curve((float)i / 64.0f,amount + s.moved));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
