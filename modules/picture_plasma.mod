# makes a moving picture for a wire: soft colors that flow through each other, rings, rays or tiles. connect it to picture_land or picture_tones to hear
# it, or to picture_echo and the others in this group to change it first. push makes it jump ahead, for a beat or an envelope

module picture_plasma
group pictures
uses gfx
main kind speed size hue
in param kind = 0 min 0 max 3 show waves/rings/rays/tiles
in param speed = 0.3 min -4 max 4                           # how fast it flows. 0 stands still, and below 0 is backwards
in param size = 2 min 1 max 8 face number show whole        # how many times it is there, from side to side. the edges always fit
in param bend = 0.5 min 0 max 1                             # the waves are bent by each other
in param hue = 0.6 min 0 max 1                              # the color
in param colors = 0.3 min 0 max 1                           # how many other colors there are. 0 is only one
in param sharp = 0.3 min 0 max 1                            # soft waves, or edges
in signal push                                              # how fast it goes, added to speed
in signal move_hue                                          # added to the color
out picture out
size 170 170
include:
    static inline float picture_plasma_sin(float x) { return sinf(6.2831853f * x); }
state:
    moving_maker maker;
    double time;
    float now, size, hue, move;
sample:
    s.time += (double)((speed + fminf(fmaxf(push,-100.0f),100.0f)) / sr) * 0.2;
    if (fabs(s.time) >= 1000.0) s.time = 0.0;
    s.move = fminf(fmaxf(move_hue,-1000.0f),1000.0f);
    const moving_work work = moving_begin(&s.maker,sr,30.0f);
    if (work.is_new) { s.now = (float)(s.time - floor(s.time)); s.size = floorf(size + 0.5f); s.hue = hue + s.move; }
    const int what = (int)(kind + 0.5f);
    for (int i=work.first; i<work.last; i++) {
      const float x = moving_x(i), y = moving_y(i), n = s.size, t = s.now;
      const float a = bend * 0.35f * picture_plasma_sin(n * (x + y) - t), b = bend * 0.35f * picture_plasma_sin(n * (y - x) + 2.0f * t);
      const float px = picture_plasma_sin(x - 0.25f + 0.12f * a), py = picture_plasma_sin(y - 0.25f + 0.12f * b);       // -1 to 1 from the middle, and the edges fit
      float wave;
      if (what == 1) wave = picture_plasma_sin(0.5f * n * (px + py + 2.0f) + 2.0f * t + 0.5f * a);
      else if (what == 2) wave = picture_plasma_sin(n * atan2f(y - 0.5f + 0.1f * a,x - 0.5f + 0.1f * b) / 6.2831853f + t + b);
      else if (what == 3) wave = picture_plasma_sin(n * x + a) * picture_plasma_sin(n * y + b) * picture_plasma_sin(t + 0.25f * (px - py)) * 1.4f;
      else wave = 0.55f * picture_plasma_sin(n * x + a + t) + 0.45f * picture_plasma_sin(n * y + b - t);
      wave *= 1.0f + 6.0f * sharp * sharp;
      wave = wave / sqrtf(1.0f + 0.6f * wave * wave);
      float rgb[3];
      moving_hue(s.hue + colors * (0.35f * wave + 0.5f * a),0.85f,fminf(fmaxf(0.5f + 0.48f * wave,0.0f),1.0f),rgb);
      moving_set(&s.maker,i,rgb[0],rgb[1],rgb[2]);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
