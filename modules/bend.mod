# bends something that goes from 0 to 1, or turns it around so it goes from 1 to 0. drag up and down in the picture: from slow at the start
# (exponential) to fast at the start (logarithmic). a double-click makes it straight

module bend
group math
uses gfx widgets
main bend way
in signal in
in param bend = 0 min -1 max 1
in param way = 0 min 0 max 1 show up/down
out signal out
size 90 70
state:
    float last;
sample:
    s.last = widget_limit(in);
    out = widget_bend(s.last,bend);
    if (way > 0.5f) out = 1.0f - out;
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 12.0f;
    const float now = (way > 0.5f) ? 1.0f - widget_bend(s.last,bend) : widget_bend(s.last,bend);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    for (int part=0; part<2; part++) {
      gfx_begin();
      if (part == 0) gfx_move(6,6.0f + h);
      for (int i=0; i<=64; i++) {
        const float x = (float)i / 64.0f, y = widget_bend(x,bend);
        gfx_to(6.0f + w * x,6.0f + h * ((way > 0.5f) ? y : 1.0f - y));
      }
      if (part == 0) gfx_to(6.0f + w,6.0f + h);
      gfx_theme(gfx_accent,part ? 1.0f : 0.2f);
      gfx_width((mouse_over || mouse_down) ? 3 : 2);
      if (part) gfx_stroke(); else gfx_fill();
    }
    gfx_theme(gfx_second,1.0f);
    gfx_disc(6.0f + w * s.last,6.0f + h * (1.0f - now),3.5f);
mouse:
    if (mouse_begin) mouse_keep[0] = bend;
    if (mouse_twice) { bend = 0.0f; mouse_keep[1] = 1.0f; }
    else if (mouse_down && !mouse_begin && (mouse_keep[1] < 0.5f)) {
      mouse_keep[0] = gfx_limit(mouse_keep[0] + mouse_move_y * 0.012f * ((way > 0.5f) ? -1.0f : 1.0f) * (mouse_shift ? 0.2f : 1.0f),-1.0f,1.0f);
      bend = mouse_keep[0];
    }
