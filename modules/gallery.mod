# everything in the unit gfx, to look at and copy from. click for the next page

module gallery
group look
uses gfx
picture file = record.png
in param page = 1 min 1 max 6 show whole
size 320 200
gfx:
    float t = gfx_time;
    float list[64];
    for (int i=0; i<64; i++) list[i] = sinf((float)i * 0.2f + t) * (0.3f + 0.7f * gfx_noise((float)i * 0.15f + t));
    const char* const titles[] = { "shapes", "lists of numbers", "light and colors", "things", "pictures", "depth" };
    int now = (int)page - 1;
    gfx_theme(gfx_back,1.0f);
    gfx_box(0,0,gfx_w,gfx_h,6);
    gfx_scale(gfx_w / 320.0f,gfx_h / 200.0f);                 // so the numbers below fit in any size
    gfx_theme(gfx_dim,1.0f);
    gfx_text(10,16,11,-1,titles[now]);
    gfx_number(310,16,11,1,page,0);
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    if (now == 0) {
      gfx_box(12,28,60,40,8);
      gfx_box_frame(84,28,60,40,8);
      gfx_oval(156,28,60,40);
      gfx_pie(250,48,20,-1.57f,-1.57f + 6.28f * (0.5f + 0.5f * sinf(t)));
      gfx_ring(292,48,20,12);
      gfx_theme(gfx_second,1.0f);
      gfx_polygon(36,102,22,3,t * 0.5f);
      gfx_polygon(84,102,22,6,0);
      gfx_star(134,102,22,10,5,sinf(t) * 0.3f);
      gfx_star(184,102,22,17,16,t);
      gfx_triangle(214,122,234,82,254,122);
      gfx_arrow(268,122,306,84,12);
      gfx_theme(gfx_bright,0.8f);
      gfx_dashes(12,140,148,140,6,4);
      gfx_cable(12,152,148,152,25);
      gfx_grid(170,136,60,50,6,5);
      gfx_begin();                                            // a curve, with a shape that has a hole
      gfx_move(245,136);
      gfx_curve(265,120,290,160,308,136);
      gfx_to(308,186);
      gfx_to(245,186);
      gfx_close();
      gfx_move(262,152);
      gfx_to(292,152);
      gfx_to(292,176);
      gfx_to(262,176);
      gfx_close();
      gfx_hole();
      gfx_fill();
    }
    if (now == 1) {
      gfx_wave(list,64,12,28,140,45,-1,1);
      gfx_wave_fill(list,64,168,28,140,45,-1,1);
      gfx_theme(gfx_second,1.0f);
      gfx_bars(list,32,12,84,140,45,-1,1);
      gfx_scroll(list,64,(int)(t * 20.0f) % 64,168,84,140,45,-1,1);
      gfx_ring_wave(list,64,0,82,164,20,8);
      gfx_dashes(168,164,308,164,4,4);
    }
    if (now == 2) {
      gfx_glow(50,56,34);
      gfx_shadow(100,36,60,40,8,12);
      gfx_box(100,36,60,40,8);
      gfx_shine(180,36,60,40,8);
      gfx_line_glow(256,76,308,36,8);
      for (int i=0; i<30; i++) {
        gfx_hue((float)i / 30.0f,0.8f,1,1);
        gfx_rect(12.0f + (float)i * 9.9f,96,10,16);
        gfx_heat((float)i / 29.0f,1);
        gfx_rect(12.0f + (float)i * 9.9f,116,10,16);
      }
      gfx_hex(0xff4060,1);                                    // from the one before to the last one
      gfx_hex(0x4060ff,1);
      gfx_fade(12,0,152,0);
      gfx_box(12,142,140,46,8);
      gfx_hex(0xffffc0,1);
      gfx_hex(0x803000,1);
      gfx_fade_round(230,158,2,30);
      gfx_disc(238,165,23);
    }
    if (now == 3) {
      float much = 0.5f + 0.5f * sinf(t);
      gfx_knob(42,58,28,much);
      gfx_slider(86,30,16,56,much);
      gfx_slider(116,30,110,16,much);
      gfx_meter(116,58,110,10,much,24);
      gfx_meter(240,30,10,56,much,16);
      gfx_lamp(274,40,6,much);
      gfx_button(116,74,50,18,"off",0);
      gfx_button(174,74,50,18,"on",1);
      gfx_theme(gfx_bright,1.0f);
      gfx_label(262,56,46,30,"label");
      float keys[128] = {0};
      keys[36 + (int)(t * 4.0f) % 24] = 1.0f;
      gfx_keys(12,106,296,80,36,3,keys);
    }
    if (now == 4) {
      unsigned int pixels[16 * 16];
      for (int i=0; i<256; i++) pixels[i] = gfx_heat_pixel(gfx_noise((float)(i % 16) * 0.4f + t) * gfx_noise((float)(i / 16) * 0.4f - t) * 1.6f);
      float w = gfx_picture_w(file), h = gfx_picture_h(file);
      gfx_picture(file,12,28,70,70);
      gfx_picture_part(file,w * 0.25f,h * 0.25f,w * 0.5f,h * 0.5f,92,28,70,70);
      gfx_theme(gfx_second,1.0f);
      gfx_picture_colored(file,172,28,70,70);
      gfx_push();
      gfx_shift(282,63);
      gfx_turn(t);
      gfx_alpha(0.5f);
      gfx_picture(file,-26,-26,52,52);
      gfx_pop();
      gfx_pixels(pixels,16,16,12,112,140,76,0);
      gfx_pixels(pixels,16,16,168,112,140,76,1);
    }
    if (now == 5) {
      gfx_view view = gfx_look(100,115,55,t * 0.5f,0.4f);
      for (int i=0; i<4; i++) {                               // a box
        float x = (i & 1) ? 1.0f : -1.0f, y = (i & 2) ? 1.0f : -1.0f;
        gfx_line_3d(&view,x,y,-1,x,y,1);
        gfx_line_3d(&view,x,-1,y,x,1,y);
        gfx_line_3d(&view,-1,x,y,1,x,y);
      }
      gfx_view ball = gfx_look(235,115,65,-t * 0.7f,0.3f);
      for (int i=0; i<200; i++) {                             // points all over a ball
        float y = 1.0f - 2.0f * ((float)i + 0.5f) / 200.0f, r = sqrtf(1.0f - y * y), a = (float)i * 2.3999632f;
        gfx_place at = gfx_point_3d(&ball,cosf(a) * r,y,sinf(a) * r);
        gfx_theme(gfx_second,gfx_map(at.size,0.8f,1.3f,0.1f,1.0f));
        gfx_disc(at.x,at.y,1.8f * at.size);
      }
    }
mouse:
    if (mouse_begin) page = (page < 6.0f) ? page + 1.0f : 1.0f;
