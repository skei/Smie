# turns down what is loud, so the rest can be louder. drag in the picture: the line is the threshold, the sound itself
# is how loud it comes out, and the dots on the curve are the ratio and the knee. a double-click takes one of them back

module compressor
group effects
uses dynamics
main threshold ratio
in signal left
in signal right = left
in signal listen_left = left                 # listens to this instead, when something is connected
in signal listen_right = listen_left or right
in param threshold = -20 min -60 max 0 unit dB
in param ratio = 4 min 1 max 20 scale log
in param attack = 0.005 min 0.0001 max 0.2 unit s scale log
in param release = 0.15 min 0.01 max 2 unit s scale log
in param gain = 0 min 0 max 30 unit dB                  # makes it louder afterwards
in param knee = 6 min 0 max 30 unit dB                  # how wide the bend is. 0 is a sharp corner
out signal left_out
out signal right_out
meter less
size 360 170
include:
    /* the curve has -60 to 6 dB, both across and up */
    static float compressor_less(float over, float ratio, float knee) {        /* how much is taken away. over: dB above the threshold */
      const float half = knee * 0.5f;
      if (over <= -half) return 0.0f;
      return ((over >= half) ? over : (over + half) * (over + half) / (2.0f * knee)) * (1.0f - 1.0f / ratio);
    }
    static float compressor_split(float w, float h) { return w - ((h < w * 0.45f) ? h : w * 0.45f); }     /* the curve is to the right of this */
    static float compressor_x(float db, float w, float h) {
      const float left = compressor_split(w,h);
      return left + (w - left) * (db + 60.0f) / 66.0f;
    }
    static float compressor_knee_x(float threshold, float knee, float w, float h) {     /* the dot for the knee is a little outside of the bend */
      return fmaxf(compressor_x(threshold - knee * 0.5f,w,h) - 12.0f,compressor_split(w,h) + 5.0f);
    }
    /* what is at this place: 1 threshold, 2 gain, 3 ratio, 4 knee */
    static int compressor_at(float x, float y, float w, float h, float threshold, float ratio, float knee) {
      const float left = compressor_split(w,h), line = dynamics_y(threshold,0,h,-60,6);
      const float knee_x = compressor_knee_x(threshold,knee,w,h);
      const float end_y = dynamics_y(6.0f - compressor_less(6.0f - threshold,ratio,knee),0,h,-60,6);
      if (x < left) return (fabsf(y - line) < 8.0f) ? 1 : 2;
      const float to_line = hypotf(x - compressor_x(threshold,w,h),y - line);
      const float to_end = hypotf(x - w + 5.0f,y - end_y);
      const float to_knee = hypotf(x - knee_x,y - dynamics_y(-60.0f + 66.0f * (knee_x - left) / (w - left),0,h,-60,6));
      if ((to_knee < 9.0f) && (to_knee < to_line)) return 4;
      if ((to_line < 9.0f) && (to_line <= to_end)) return 1;
      if (to_end < 14.0f) return 3;
      return (x < compressor_x(threshold,w,h)) ? 1 : 3;           /* the curve itself: before the bend, and after it */
    }
state:
    dynamics_past past;
    float less;      // 0 to 1, where 1 is 24 dB
    float now;       // how much is taken away, in dB
    float gain;      // follows the knob in about 20 ms
    float down;
    float up;
    float speed;
    float peak;      // for the dot on the curve
    float fall;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.02f * sr));
    s.fall = expf(-1.0f / (0.15f * sr));
block:
    if (!s.started) { s.gain = gain; s.started = 1; }
    s.down = 1.0f - expf(-1.0f / (attack * sr));
    s.up = 1.0f - expf(-1.0f / (release * sr));
    s.less = (s.now < 24.0f) ? s.now / 24.0f : 1.0f;
sample:
      float peak = fmaxf(fabsf(listen_left),fabsf(listen_right));
      float want = compressor_less(20.0f * log10f(peak + 1e-6f) - threshold,ratio,knee);
      float volume;
      s.now += ((want > s.now) ? s.down : s.up) * (want - s.now);
      s.gain += s.speed * (gain - s.gain);
      volume = powf(10.0f,(s.gain - s.now) * 0.05f);
      left_out = left * volume;
      right_out = right * volume;
      s.peak = (peak > s.peak) ? peak : s.peak * s.fall;
      dynamics_add(&s.past,peak,left_out,right_out,s.now,sr);
gfx:
    const float w = gfx_w, h = gfx_h;
    const float left = compressor_split(w,h), size = w - left;
    const float line = dynamics_y(threshold,0,h,-60,6), corner = compressor_x(threshold,w,h);
    const float knee_x = compressor_knee_x(threshold,knee,w,h);
    const float knee_y = dynamics_y(-60.0f + 66.0f * (knee_x - left) / size,0,h,-60,6);
    const float end_y = dynamics_y(6.0f - compressor_less(6.0f - threshold,ratio,knee),0,h,-60,6);
    int at = 0;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = compressor_at(mouse_x,mouse_y,w,h,threshold,ratio,knee);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    dynamics_draw(gfx,&s.past,0,0,left,h,-60,6);
    dynamics_draw_less(gfx,&s.past,0,0,left,h,-60,6);
    gfx_theme(gfx_dim,0.12f);                                 // the box with the curve
    gfx_rect(left,0,size,h);
    gfx_theme(gfx_dim,0.35f);
    gfx_width(1);
    gfx_line(left,h,w,0);
    gfx_begin();
    for (int i=0; i<=66; i++) {
      const float db = -60.0f + (float)i;
      gfx_to(compressor_x(db,w,h),dynamics_y(db - compressor_less(db - threshold,ratio,knee),0,h,-60,6));
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width((at >= 3) ? 3.0f : 2.0f);
    gfx_stroke();
    dynamics_line(gfx,0,corner,line,at == 1);
    if (s.peak > 0.001f) {                                    // how loud it is now
      const float db = fminf(dynamics_db(s.peak),6.0f);
      const float y = dynamics_y(db - compressor_less(db - threshold,ratio,knee),0,h,-60,6);
      gfx_theme(gfx_second,0.35f);
      gfx_disc(compressor_x(db,w,h),y,7);
      gfx_theme(gfx_second,1.0f);
      gfx_disc(compressor_x(db,w,h),y,3.5f);
    }
    dynamics_handle(gfx,corner,line,at == 1);
    dynamics_handle(gfx,w - 5.0f,end_y,at == 3);
    dynamics_handle(gfx,knee_x,knee_y,at == 4);
    if (at == 1) dynamics_text(gfx,left - 4.0f,(line > 24.0f) ? line - 13.0f : line + 14.0f,w,threshold,1,"dB threshold");
    if (at == 2) dynamics_text(gfx,left - 4.0f,h - 12.0f,w,gain,1,"dB louder");
    if (at == 3) dynamics_text(gfx,w - 4.0f,(end_y > 24.0f) ? end_y - 16.0f : end_y + 17.0f,w,ratio,1,": 1");
    if (at == 4) dynamics_text(gfx,knee_x + 40.0f,(knee_y < h - 28.0f) ? knee_y + 18.0f : knee_y - 18.0f,w,knee,1,"dB knee");
mouse:
    /* keep[0] is what is dragged, and keep[1] is where its value would be without any limits */
    const float db = -mouse_move_y * 66.0f / gfx_h * (mouse_shift ? 0.2f : 1.0f);
    if (mouse_begin) {
      mouse_keep[0] = (float)compressor_at(mouse_x,mouse_y,gfx_w,gfx_h,threshold,ratio,knee);
      mouse_keep[1] = (mouse_keep[0] == 1.0f) ? threshold : (mouse_keep[0] == 2.0f) ? gain : (mouse_keep[0] == 3.0f) ? 1.0f / ratio : knee;
    }
    if (mouse_twice) {
      if (mouse_keep[0] == 1.0f) threshold = -20.0f;
      if (mouse_keep[0] == 2.0f) gain = 0.0f;
      if (mouse_keep[0] == 3.0f) ratio = 4.0f;
      if (mouse_keep[0] == 4.0f) knee = 6.0f;
      mouse_keep[0] = 0.0f;
    }
    else if (mouse_down && !mouse_begin) {
      if (mouse_keep[0] == 1.0f) threshold = mouse_keep[1] += db;
      if (mouse_keep[0] == 2.0f) gain = mouse_keep[1] += db;
      if (mouse_keep[0] == 3.0f) {                            // the right end of the curve goes along
        mouse_keep[1] += db / fmaxf(6.0f - threshold,6.0f);
        ratio = 1.0f / fmaxf(mouse_keep[1],0.05f);
      }
      if (mouse_keep[0] == 4.0f) {                            // away from the corner makes it wider
        const float size = gfx_w - compressor_split(gfx_w,gfx_h);
        mouse_keep[1] += (mouse_move_y / gfx_h - mouse_move_x / size) * 66.0f * (mouse_shift ? 0.2f : 1.0f);
        knee = mouse_keep[1];
      }
    }
