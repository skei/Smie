# plays the wave faster, and waits for the rest of the time. the note is the same, but the tone moves, as when a mouth changes shape.
# best with waves that begin and end at 0, like shape_sine and shape_window

module phase_formant
group phase
size 80 50
in signal phase
in param speed = 3 min 1 max 32 scale log smooth 0.01
in signal mod             # added to the speed
out signal out
include:
static inline float phase_formant(float p, float speed) {
  float x = 0.5f + (p - 0.5f) * ((speed > 1.0f) ? speed : 1.0f);
  return (x > 0.0f) ? ((x < 1.0f) ? x : 1.0f) : 0.0f;
}
state:
    float moved;            // the last mod, for the picture
sample:
      s.moved = mod;
      out = phase_formant(phase,speed + mod);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_formant((float)i / 64.0f,speed + s.moved));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
