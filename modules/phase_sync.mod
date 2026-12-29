# as phase_times, but any number: the wave is cut off where the phase starts over, as in hard sync, with only one phasor.
# put smooth_jumps after the wave, with wrap_out to wrap

module phase_sync
group phase
size 80 50
in signal phase
in signal step            # these three from the phasor
in signal wrap
in param times = 2.5 min 1 max 32 scale log smooth 0.01
in signal mod             # added to times
out signal out
out signal wrap_out
include:
static inline float phase_sync(float p, float times) {
  p *= times;
  p -= floorf(p);
  return (p < 1.0f) ? p : 0.0f;
}
state:
    float moved;            // the last mod, for the picture
sample:
      float many = (times + mod > 1.0f) ? times + mod : 1.0f;
      float fast = fabsf(step * many);
      s.moved = mod;
      out = phase_sync(phase,many);
      wrap_out = wrap;                                         // where the phasor starts over
      if ((wrap <= 0.0f) && (out < fast)) wrap_out = (fast < 1.0f) ? 1.0f - out / fast : 1.0f;       // or only this one
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float x = gfx_w * (0.06f + 0.88f * (float)i / 64.0f);
      float y = gfx_h * (0.92f - 0.84f * phase_sync((float)i / 64.0f,(times + s.moved > 1.0f) ? times + s.moved : 1.0f));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
