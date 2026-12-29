# makes the sound dirtier by bending it, and you bend the curve: the two corners are how loud it can be, up and down, and
# sideways how much it is pushed into them. the dot on the curve makes the corner round or sharp. different corners
# up and down sound warmer. a double-click takes one of them back. in a container with oversampling it is cleaner

module shaper
group effects
uses dynamics
main drive hard
in signal left
in signal right = left
in param drive = 12 min 0 max 36 unit dB
in param hard = 0.35 min 0 max 1                                    # 0 is round, 1 is a sharp corner
in param top = 0.8 min 0.05 max 1                                   # how far up it can go
in param bottom = 0.8 min 0.05 max 1                                # and down
in param mix = 1 min 0 max 1
out signal left_out
out signal right_out
size 420 170
include:
    static float shaper_power(float hard) { return 1.2f * powf(14.0f,hard); }
    static float shaper_bend(float x, float gain, float power, float top, float bottom) {
      const float most = (x > 0.0f) ? top : bottom, u = x * gain / most;
      const float size = fabsf(u) + 1e-12f;
      if (size <= 1.0f) return u * most / powf(1.0f + powf(size,power),1.0f / power);
      return ((u > 0.0f) ? most : -most) / powf(1.0f + powf(size,-power),1.0f / power);        /* the same, but never too large for a float */
    }
    /* the curve has -1.1 to 1.1, both across and up. it is to the right of this */
    static float shaper_split(float w, float h) { return w - ((h < w * 0.5f) ? h : w * 0.5f); }
    static float shaper_y(float value, float h) { return h * (0.5f - value / 2.2f); }
    static float shaper_x(float value, float w, float h) { return shaper_split(w,h) + (w - shaper_split(w,h)) * (0.5f + value / 2.2f); }
    /* what is at this place: 1 the corner above, 2 the one below, 3 the bend, 4 only how much */
    static int shaper_at(float x, float y, float w, float h, float gain, float power, float top, float bottom) {
      const float up = hypotf(x - shaper_x(top / gain,w,h),y - shaper_y(top,h)), down = hypotf(x - shaper_x(-bottom / gain,w,h),y - shaper_y(-bottom,h));
      const float bend = hypotf(x - shaper_x(top / gain,w,h),y - shaper_y(shaper_bend(top / gain,gain,power,top,bottom),h));
      if ((up < 10.0f) && (up <= bend)) return 1;
      if (bend < 10.0f) return 3;
      if (down < 10.0f) return 2;
      if (x < shaper_split(w,h)) return 4;
      return (y < h * 0.5f) ? 1 : 2;
    }
state:
    float now[5];                  // the knobs, softer: gain, power, top, bottom and mix
    float want[5];
    float speed;
    float slow;                    // of the filter that takes away what isn't sound, when the corners are different
    float below[2];
    float before[2048];            // for the picture
    float after[2048];
    float peak;
    float fall;
    uint32_t pos;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
    s.slow = 1.0f - expf(-9.42f / sr);                          // 1.5 Hz
    s.fall = expf(-1.0f / (0.1f * sr));
block:
    s.want[0] = powf(10.0f,drive * 0.05f);
    s.want[1] = shaper_power(hard);
    s.want[2] = top;
    s.want[3] = bottom;
    s.want[4] = mix;
    if (!s.started) { memcpy(s.now,s.want,sizeof(s.now)); s.started = 1; }
sample:
    const float in[2] = { left, right };
    float out[2];
    for (int i=0; i<5; i++) s.now[i] += s.speed * (s.want[i] - s.now[i]);
    for (int j=0; j<2; j++) {
      const float wet = shaper_bend(in[j],s.now[0],s.now[1],s.now[2],s.now[3]);
      s.below[j] += s.slow * (wet - s.below[j]);
      out[j] = in[j] + s.now[4] * (wet - s.below[j] - in[j]);
    }
    left_out = out[0];
    right_out = out[1];
    s.before[s.pos & 2047u] = 0.5f * (left + right);
    s.after[s.pos & 2047u] = 0.5f * (out[0] + out[1]);
    s.pos += 1u;
    s.peak = fmaxf(fmaxf(fabsf(left),fabsf(right)),s.peak * s.fall);
gfx:
    const float w = gfx_w, h = gfx_h, split = shaper_split(w,h);
    const float gain = powf(10.0f,drive * 0.05f), power = shaper_power(hard);
    const float up_x = shaper_x(top / gain,w,h), down_x = shaper_x(-bottom / gain,w,h), bend_y = shaper_y(shaper_bend(top / gain,gain,power,top,bottom),h);
    int at = 0;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = shaper_at(mouse_x,mouse_y,w,h,gain,power,top,bottom);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    gfx_theme(gfx_dim,0.12f);
    gfx_rect(split,0,w - split,h);
    gfx_theme(gfx_dim,0.3f);
    gfx_width(1);
    gfx_line(0,h * 0.5f,w,h * 0.5f);
    gfx_line(split + (w - split) * 0.5f,0,split + (w - split) * 0.5f,h);
    uint32_t start = s.pos - 2000u;                           // it begins where the sound goes up through the middle, so it stands still
    for (int i=0; i<1000; i++) if ((s.before[(start + (uint32_t)i) & 2047u] <= 0.0f) && (s.before[(start + (uint32_t)i + 1u) & 2047u] > 0.0f)) { start += (uint32_t)i; break; }
    gfx_push();
    gfx_clip(0,0,split,h);
    for (int part=0; part<2; part++) {
      const float* list = part ? s.after : s.before;
      gfx_begin();
      for (int i=0; i<960; i+=2) gfx_to(split * (float)i / 958.0f,shaper_y(list[(start + (uint32_t)i) & 2047u],h));
      if (part) gfx_theme(gfx_accent,1.0f);
      else gfx_theme(gfx_dim,0.8f);
      gfx_width(1.5f);
      gfx_stroke();
    }
    gfx_pop();
    gfx_theme(gfx_dim,0.5f);                                  // the corners, without the bend
    gfx_width(1);
    gfx_begin();
    gfx_move(split,shaper_y(-bottom,h));
    gfx_to(down_x,shaper_y(-bottom,h));
    gfx_to(up_x,shaper_y(top,h));
    gfx_to(w,shaper_y(top,h));
    gfx_stroke();
    gfx_begin();
    for (int i=0; i<=120; i++) {
      const float x = -1.1f + 2.2f * (float)i / 120.0f;
      gfx_to(shaper_x(x,w,h),shaper_y(shaper_bend(x,gain,power,top,bottom),h));
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width((at == 3) ? 3.0f : 2.0f);
    gfx_stroke();
    if (s.peak > 0.001f) {                                    // how much of it is used now
      const float peak = fminf(s.peak,1.1f);
      gfx_begin();
      for (int i=0; i<=60; i++) {
        const float x = peak * ((float)i / 30.0f - 1.0f);
        gfx_to(shaper_x(x,w,h),shaper_y(shaper_bend(x,gain,power,top,bottom),h));
      }
      gfx_theme(gfx_second,0.9f);
      gfx_width(3);
      gfx_stroke();
    }
    dynamics_handle(gfx,up_x,bend_y,at == 3);
    dynamics_handle(gfx,down_x,shaper_y(-bottom,h),(at == 2) || (at == 4));
    dynamics_handle(gfx,up_x,shaper_y(top,h),(at == 1) || (at == 4));
    if ((at == 1) || (at == 2) || (at == 4)) dynamics_text(gfx,split - 4.0f,h - 12.0f,w,drive,1,"dB drive");
    if ((at == 1) || (at == 2)) dynamics_text(gfx,split - 4.0f,h - 29.0f,w,((at == 1) ? top : bottom) * 100.0f,0,(at == 1) ? "% up" : "% down");
    if (at == 3) dynamics_text(gfx,split - 4.0f,h - 12.0f,w,hard * 100.0f,0,"% hard");
mouse:
    /* keep: what is dragged, and where it is, across and up */
    const float w = gfx_w, h = gfx_h, much = mouse_shift ? 0.2f : 1.0f, size = 2.2f / (w - shaper_split(w,h));
    const float gain = powf(10.0f,drive * 0.05f);
    if (mouse_begin) {
      mouse_keep[0] = (float)shaper_at(mouse_x,mouse_y,w,h,gain,shaper_power(hard),top,bottom);
      mouse_keep[1] = ((mouse_keep[0] == 2.0f) ? bottom : top) / gain;
      mouse_keep[2] = (mouse_keep[0] == 1.0f) ? top : (mouse_keep[0] == 2.0f) ? bottom : (mouse_keep[0] == 3.0f) ? hard : drive;
    }
    if (mouse_twice) {
      if (mouse_keep[0] == 1.0f) { top = 0.8f; drive = 12.0f; }
      if (mouse_keep[0] == 2.0f) { bottom = 0.8f; drive = 12.0f; }
      if (mouse_keep[0] == 3.0f) hard = 0.35f;
      if (mouse_keep[0] == 4.0f) drive = 12.0f;
      mouse_keep[0] = 0.0f;
    }
    else if (mouse_down && !mouse_begin) {
      const float up = -mouse_move_y * 2.2f / h * much;
      if (mouse_keep[0] == 1.0f) { top = mouse_keep[2] += up; mouse_keep[1] += mouse_move_x * size * much; }
      if (mouse_keep[0] == 2.0f) { bottom = mouse_keep[2] -= up; mouse_keep[1] -= mouse_move_x * size * much; }
      if ((mouse_keep[0] == 1.0f) || (mouse_keep[0] == 2.0f)) {           // the other corner has the same drive
        const float most = fminf(fmaxf(mouse_keep[2],0.05f),1.0f);
        drive = 20.0f * log10f(most / fmaxf(mouse_keep[1],0.005f));
      }
      if (mouse_keep[0] == 3.0f) hard = mouse_keep[2] += up / top * 2.0f;
      if (mouse_keep[0] == 4.0f) drive = mouse_keep[2] += up * 20.0f;     // the sound itself: up is more
    }
