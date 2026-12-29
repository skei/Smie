# a knob that draws itself. copy it, and draw your own: "face gfx" makes the picture something that can be turned

module dial
group controls
in param value = 0.5 min 0 max 1 face gfx
out param out
size 70 70
block:
    out = value;
gfx:
    float x = gfx_w * 0.5f;
    float y = gfx_h * 0.5f;
    float r = ((gfx_w < gfx_h) ? gfx_w : gfx_h) * 0.5f;
    float angle = 2.356194f + 4.712389f * value;              // 0 is down to the left
    gfx_theme(gfx_back,1.0f);
    gfx_disc(x,y,r * 0.95f);
    for (int i=0; i<=20; i++) {                               // lamps around it
      float a = 2.356194f + 4.712389f * (float)i / 20.0f;
      gfx_theme(gfx_accent,((float)i <= value * 20.0f + 0.01f) ? 1.0f : 0.15f);
      gfx_disc(x + cosf(a) * r * 0.8f,y + sinf(a) * r * 0.8f,r * 0.05f);
    }
    gfx_theme(gfx_bright,1.0f);
    gfx_width(r * 0.08f);
    gfx_line(x + cosf(angle) * r * 0.3f,y + sinf(angle) * r * 0.3f,x + cosf(angle) * r * 0.65f,y + sinf(angle) * r * 0.65f);
    gfx_number(x,y + r * 0.08f,r * 0.25f,0,value * 100.0f,0);
