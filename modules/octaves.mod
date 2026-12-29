# nine octaves of the sound, with the highest at the top, and a line in each to drag: to the right is louder. all the way to the
# left is off. a double-click takes one back. made with wavelets, so the high octaves are precise in time, and hits stay hits.
# clean takes away what is softest, in all of them

module octaves
group filters
uses wavelets gfx dynamics
latency 0.045 or 0.01 0.025 0.09       # a longer one keeps the octaves better apart
tail latency
main sub bass low body middle upper bright sharp air
in signal left
in signal right = left
in param sub = 0 min -60 max 12 unit dB          # below 94 Hz. -60 is off
in param bass = 0 min -60 max 12 unit dB         # 94 to 188 Hz
in param low = 0 min -60 max 12 unit dB          # to 375 Hz
in param body = 0 min -60 max 12 unit dB         # to 750 Hz
in param middle = 0 min -60 max 12 unit dB       # to 1500 Hz
in param upper = 0 min -60 max 12 unit dB        # to 3 kHz
in param bright = 0 min -60 max 12 unit dB       # to 6 kHz
in param sharp = 0 min -60 max 12 unit dB        # to 12 kHz
in param air = 0 min -60 max 12 unit dB          # above 12 kHz
in param clean = -100 min -100 max -10 unit dB   # what is softer than this disappears. -100 is off
out signal left_out
out signal right_out
size 420 220
include:
    enum { octaves_past = 240 };
    static float octaves_gain(float db) { return (db <= -59.9f) ? 0.0f : powf(10.0f,db / 20.0f); }
    static float octaves_x(float db, float w) { return 4.0f + (w - 8.0f) * (db + 60.0f) / 72.0f; }
state:
    wavelets_sound sound[2];
    float now[wavelets_levels + 1];
    float past[octaves_past][9];         // how loud each octave was, for the picture. 0 to 1
    float most[9];
    int count;
    int wait;
    uint32_t pos;
    int started;
init:
    wavelets_start(&s.sound[0],latency,sr);
    wavelets_start(&s.sound[1],latency,sr);
    s.wait = (int)lroundf(fmaxf(sr / 94.0f / (float)s.sound[0].size,1.0f));
sample:
    const int is_new = wavelets_next(&s.sound[0],left,&left_out);
    wavelets_next(&s.sound[1],right,&right_out);
    if (is_new) {
      const float db[9] = { sub, bass, low, body, middle, upper, bright, sharp, air };
      const float least = (clean <= -99.9f) ? 0.0f : powf(10.0f,clean / 20.0f);
      for (int i=0; i<=s.sound[0].levels; i++) {
        const int octave = wavelets_octave(&s.sound[0],i), count = s.sound[0].count[i];
        const float large = wavelets_large(&s.sound[0],i), limit = least * large, want = octaves_gain(db[octave]);
        const float from = s.started ? s.now[i] : want, step = (want - from) / (float)count;
        float sum = 0.0f;
        for (int j=0; j<2; j++) {
          float* list = s.sound[j].list[i];
          for (int k=0; k<count; k++) {
            float x = list[k];
            if (limit > 0.0f) x = (fabsf(x) > limit) ? x - ((x > 0.0f) ? limit : -limit) : 0.0f;     // nothing jumps when it passes the limit
            x *= from + step * (float)(k + 1);
            list[k] = x;
            sum += x * x;
          }
        }
        s.now[i] = want;
        const float loud = sqrtf(sum / (float)(count * 2)) / large;
        s.most[octave] = fmaxf(s.most[octave],loud);
      }
      s.started = 1;
      wavelets_finish(&s.sound[0]);
      wavelets_finish(&s.sound[1]);
      if (++s.count >= s.wait) {
        for (int i=0; i<9; i++) {
          s.past[s.pos % octaves_past][i] = gfx_part(dynamics_db(s.most[i]) + 1.5f * (float)i,-60.0f,-6.0f);    // high ones are weaker
          s.most[i] = 0.0f;
        }
        s.pos++;
        s.count = 0;
      }
    }
gfx:
    const char* names[9] = { "sub", "bass", "low", "body", "middle", "upper", "bright", "sharp", "air" };
    const float db[9] = { sub, bass, low, body, middle, upper, bright, sharp, air };
    const float w = gfx_w, h = gfx_h, row = h / 9.0f;
    unsigned int pixels[octaves_past * 9];
    int at = -1;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = (int)gfx_limit((h - mouse_y) / row,0.0f,8.0f);
    for (int y=0; y<9; y++) {
      for (int x=0; x<octaves_past; x++) pixels[y * octaves_past + x] = gfx_heat_pixel(0.85f * s.past[(s.pos + (uint32_t)x) % octaves_past][8 - y]);
    }
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    gfx_pixels(pixels,octaves_past,9,0,0,w,h,0);
    gfx_theme(gfx_back,1.0f);
    gfx_width(2);
    for (int i=1; i<9; i++) gfx_line(0,row * (float)i,w,row * (float)i);
    gfx_theme(gfx_bright,0.25f);
    gfx_dashes(octaves_x(0.0f,w),0,octaves_x(0.0f,w),h,3,4);                 // 0 dB
    for (int i=0; i<9; i++) {
      const float y = h - row * (float)(i + 1), x = octaves_x(db[i],w);
      const float text = gfx_limit(row * 0.55f,7.0f,13.0f);
      gfx_theme(gfx_back,0.45f);                                            // what is left of it is dimmed
      gfx_rect(x,y + 1.0f,w - x,row - 2.0f);
      gfx_theme(gfx_accent,(at == i) ? 1.0f : 0.8f);
      gfx_box(x - 2.5f,y + 2.0f,5.0f,row - 4.0f,2.5f);
      gfx_color(0,0,0,0.7f);
      gfx_text(7,y + row * 0.5f + text * 0.36f + 1.0f,text,-1,names[i]);
      gfx_theme(gfx_bright,(at == i) ? 1.0f : 0.75f);
      gfx_text(6,y + row * 0.5f + text * 0.36f,text,-1,names[i]);
      if (at == i) {
        if (db[i] <= -59.9f) { gfx_text(w - 6.0f,y + row * 0.5f + 4.0f,11,1,"off"); }
        else dynamics_text(gfx,w - 4.0f,y + row * 0.5f,w,db[i],1,"dB");
      }
    }
mouse:
    /* keep[0] is the octave, and keep[1] how loud it would be without any limits */
    float db[9] = { sub, bass, low, body, middle, upper, bright, sharp, air };
    if (mouse_begin) {
      mouse_keep[0] = gfx_limit(floorf((gfx_h - mouse_y) / gfx_h * 9.0f),0.0f,8.0f);
      mouse_keep[1] = db[(int)mouse_keep[0]];
    }
    const int i = (int)mouse_keep[0];
    if (mouse_twice) db[i] = mouse_keep[1] = 0.0f;
    else if (mouse_down && !mouse_begin) {
      mouse_keep[1] += mouse_move_x * 72.0f / (gfx_w - 8.0f) * (mouse_shift ? 0.2f : 1.0f);
      db[i] = gfx_limit(mouse_keep[1],-60.0f,12.0f);
      if ((fabsf(db[i]) < 0.5f) && !mouse_shift) db[i] = 0.0f;               // it is easy to find 0 again
    }
    if (mouse_down || mouse_twice) {
      if (i == 0) sub = db[0];
      if (i == 1) bass = db[1];
      if (i == 2) low = db[2];
      if (i == 3) body = db[3];
      if (i == 4) middle = db[4];
      if (i == 5) upper = db[5];
      if (i == 6) bright = db[6];
      if (i == 7) sharp = db[7];
      if (i == 8) air = db[8];
    }
