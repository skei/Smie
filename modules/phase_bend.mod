# phase distortion: the first half of the wave goes faster, and the last half slower. a sine after this is brighter the further
# the middle is from 0.5. put an envelope into mod, and it is like a filter that opens

module phase_bend
group phase
size 80 50
in signal phase
in param middle = 0.25 min 0.01 max 0.99 smooth 0.01      # where in the wave the middle is. 0.5 changes nothing
in signal mod             # added to the middle
out signal out
include:
static inline float phase_bend(float p, float m) {
  m = (m > 0.01f) ? ((m < 0.99f) ? m : 0.99f) : 0.01f;
  return (p < m) ? 0.5f * p / m : 0.5f + 0.5f * (p - m) / (1.0f - m);
}
state:
    float moved;            // the last mod, for the picture
sample:
      s.moved = mod;
      out = phase_bend(phase,middle + mod);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_bend((float)i / 64.0f,middle + s.moved));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
