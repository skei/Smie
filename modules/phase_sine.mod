# adds a sine to the phase. it is fm inside the wave, that always stays in tune. an envelope fits into mod

module phase_sine
group phase
size 80 50
in signal phase
in param amount = 0.2 min 0 max 2 smooth 0.01
in param times = 1 min 1 max 16 face number show whole     # how many sines there are in a wave
in signal mod             # added to the amount
out signal out
include:
static inline float phase_sine(float p, float amount, float times) {
  p += amount * sinf(6.2831853f * p * times);
  p -= floorf(p);
  return (p < 1.0f) ? p : 0.0f;
}
state:
    float moved;            // the last mod, for the picture
sample:
      s.moved = mod;
      out = phase_sine(phase,amount + mod,times);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_sine((float)i / 64.0f,amount + s.moved,times));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
