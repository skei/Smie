# the light and the colors of a picture. contrast above 1 makes the dark places darker and the light ones lighter, and that makes more sound in the modules
# that play it. hue turns all the colors around

module picture_color
group pictures
uses gfx
main light contrast hue strong
in picture in
in param light = 1 min 0 max 4                              # 1 is as it is
in param contrast = 1 min 0 max 8
in param hue = 0 min 0 max 1                                # 0 and 1 are the same
in param strong = 1 min 0 max 3                             # the colors. 0 is gray
in param negative = 0 min 0 max 1 show off/on
in param steps = 0 min 0 max 16 show whole                  # so many levels of light. 0 is all of them
in signal move_light                                        # added to light, for an envelope
in signal move_hue
out picture out
size 170 120
state:
    moving_maker maker;
    float light, c, d;
sample:
    const moving_work work = moving_with(&s.maker,in,sr);
    if (work.is_new) {
      const float a = 6.2831853f * (hue + fminf(fmaxf(move_hue,-1000.0f),1000.0f));
      s.light = fminf(fmaxf(light + move_light,0.0f),16.0f);
      s.c = cosf(a);
      s.d = sinf(a);
    }
    const float count = floorf(steps + 0.5f);
    for (int i=work.first; i<work.last; i++) {
      float rgb[3] = { 0.0f, 0.0f, 0.0f };
      if (in) for (int k=0; k<3; k++) rgb[k] = in->now[i][moving_light] + (in->now[i][k] - in->now[i][moving_light]) * strong;
      moving_turn_colors(rgb,s.c,s.d);
      for (int k=0; k<3; k++) {
        float x = fminf(fmaxf((rgb[k] - 0.5f) * contrast + 0.5f,0.0f),1.0f) * s.light;
        if (count >= 1.0f) x = floorf(fminf(x,1.0f) * count + 0.5f) / count;
        rgb[k] = (negative >= 0.5f) ? 1.0f - fminf(x,1.0f) : x;
      }
      moving_set(&s.maker,i,rgb[0],rgb[1],rgb[2]);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
