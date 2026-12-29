# goes up through the wave, and then back again. more times gives more turns, and it never jumps, so any number sounds good

module phase_mirror
group phase
size 80 50
in signal phase
in param times = 2 min 1 max 16 scale log smooth 0.01
in signal mod             # added to times
out signal out
include:
static inline float phase_mirror(float p, float times) {
  float x = 0.5f * p * times;
  x -= floorf(x);
  return (x < 0.5f) ? 2.0f * x : 2.0f - 2.0f * x;
}
state:
    float moved;            // the last mod, for the picture
sample:
      s.moved = mod;
      out = phase_mirror(phase,times + mod);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_mirror((float)i / 64.0f,times + s.moved));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
