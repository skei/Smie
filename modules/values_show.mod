# shows what is in a wire with values: bars, a path, or a landscape seen from above. text gives the number under the mouse

module values_show
group values
uses gfx
in values in
in param text = 1 min 0 max 1 show off/on
size 260 150
state:
    values_look look;
sample:
    values_see(&s.look,in);
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
    if ((text > 0.5f) && mouse_over && (s.look.size > 0)) {
      const int i = (int)(values_limit(mouse_x / gfx_w) * 0.9999f * (float)s.look.size), row = (int)(values_limit(mouse_y / gfx_h) * 0.9999f * (float)s.look.rows);
      const float value = s.look.list[((s.look.rows > 2) ? row * s.look.size : 0) + i];
      gfx_theme(gfx_bright,1.0f);
      gfx_number((mouse_x < 0.5f * gfx_w) ? gfx_w - 6.0f : 6.0f,14,11,(mouse_x < 0.5f * gfx_w) ? 1 : -1,value,(fabsf(value) < 100.0f) ? 2 : 0);
    }
