# two pictures become one. mix is only between them, and the others are how light is put together: add makes it lighter, multiply shows a where b is light,
# and difference turns the colors where they meet. move can be an lfo or an envelope

module picture_mix
group pictures
uses gfx
in picture a
in picture b
in param kind = 0 min 0 max 6 show mix/add/multiply/lighter/darker/difference/screen
in param mix = 0.5 min 0 max 1                              # 0 is only a. for the others, how much b does
in signal move                                              # added to mix
out picture out
size 170 120
state:
    moving_maker maker;
    float much;
sample:
    const moving_work work = moving_with(&s.maker,a ? a : b,sr);
    if (work.is_new) s.much = fminf(fmaxf(mix + move,0.0f),1.0f);
    const int what = (int)(kind + 0.5f);
    for (int i=work.first; i<work.last; i++) {
      float made[3];
      for (int k=0; k<3; k++) {
        const float x = a ? a->now[i][k] : 0.0f, y = b ? b->now[i][k] : 0.0f;
        const float z = (what == 1) ? x + y : (what == 2) ? x * y : (what == 3) ? fmaxf(x,y) : (what == 4) ? fminf(x,y) : (what == 5) ? fabsf(x - y) : (what == 6) ? x + y - x * y : y;
        made[k] = x + (z - x) * s.much;
      }
      moving_set(&s.maker,i,made[0],made[1],made[2]);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
