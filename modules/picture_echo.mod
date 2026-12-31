# a picture that comes back, like a camera that films its own screen: a little larger, turned, moved and in another color each time. small changes in zoom and
# spin make long tunnels and spirals. grow and turn_more can come from the sound, so it moves with the music

module picture_echo
group pictures
uses gfx
main much zoom spin colors
in picture in
in param much = 0.95 min 0 max 1                            # how much of it is left each time. 1 stays until something lighter comes
in param zoom = 1.04 min 0.8 max 1.25                       # above 1 it comes towards you, and below it goes away
in param spin = 0.01 min -0.25 max 0.25                     # turned so much each time. 0.25 is a quarter of the way around
in param colors = 0.02 min -0.25 max 0.25                   # and the colors change
in param x = 0.5                                            # what it comes from. click in the picture
in param y = 0.5
in param kind = 0 min 0 max 2 show lighter/add/over         # how the new picture is put on top. over: where it isn't black
in signal grow                                              # added to zoom
in signal turn_more                                         # added to spin
out picture out
size 170 170
state:
    moving_maker maker;
    float c, d, hue_c, hue_d;
sample:
    const moving_work work = moving_with(&s.maker,in,sr);
    if (work.is_new) {
      const float a = 6.2831853f * fminf(fmaxf(spin + turn_more,-1.0f),1.0f), big = fminf(fmaxf(zoom + grow,0.5f),2.0f);
      s.c = cosf(a) / big;
      s.d = sinf(a) / big;
      s.hue_c = cosf(6.2831853f * colors);
      s.hue_d = sinf(6.2831853f * colors);
    }
    const int what = (int)(kind + 0.5f);
    for (int i=work.first; i<work.last; i++) {
      const float a = moving_x(i) - x, b = moving_y(i) - y, px = x + a * s.c + b * s.d, py = y + b * s.c - a * s.d;
      const float* new_one = in ? in->now[i] : 0;
      float rgb[3] = { 0.0f, 0.0f, 0.0f };
      if ((px >= 0.0f) && (px <= 1.0f) && (py >= 0.0f) && (py <= 1.0f)) moving_last(&s.maker,px,py,rgb);              // nothing comes in from the other side
      moving_turn_colors(rgb,s.hue_c,s.hue_d);
      for (int k=0; k<3; k++) {
        const float x0 = new_one ? new_one[k] : 0.0f, old = fmaxf(rgb[k],0.0f) * much;
        rgb[k] = (what == 1) ? x0 + old : (what == 2) ? x0 + old * (1.0f - (new_one ? fminf(3.0f * new_one[moving_light],1.0f) : 0.0f)) : fmaxf(x0,old);
      }
      moving_set(&s.maker,i,rgb[0],rgb[1],rgb[2]);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
    if (mouse_over || mouse_down) {
      gfx_theme(gfx_bright,0.8f);
      gfx_width(1.5f);
      gfx_circle(x * gfx_w,y * gfx_h,5.0f);
    }
mouse:
    if (mouse_down) { x = fminf(fmaxf(mouse_x / gfx_w,0.0f),1.0f); y = fminf(fmaxf(mouse_y / gfx_h,0.0f),1.0f); }
    if (mouse_twice) x = y = 0.5f;
