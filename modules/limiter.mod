# never louder than the limit, and it doesn't distort. last in the chain. everything is 2 ms late.
# drag in the picture: the line is the limit, and the sound itself is how loud it goes in. a double-click takes one of them back

module limiter
group effects
uses dynamics
main gain limit
latency 0.002
in signal left
in signal right = left
in param gain = 0 min 0 max 30 unit dB                      # louder, before the limit
in param limit = -0.3 min -20 max 0 unit dB
in param release = 80 min 5 max 1000 unit ms scale log
out signal left_out
out signal right_out
meter less
size 360 130
state:
    dynamics_past past;
    float buffer[1024];      // 512 on each side
    float wants[512];
    float volumes[512];
    float smooth;
    float less;              // 0 to 1, where 1 is 24 dB
    float volume;
    float gain;              // follows the knob in about 20 ms
    float speed;
    double sum;
    uint32_t pos;
    int length;
    int started;
init:
    s.length = (int)(0.002f * sr);
    if (s.length > 500) s.length = 500;
    if (s.length < 2) s.length = 2;
    s.volume = 1.0f;
    s.speed = 1.0f - expf(-1.0f / (0.02f * sr));
    s.smooth = 1.0f;
    for (int i=0; i<512; i++) s.wants[i] = s.volumes[i] = 1.0f;
    s.sum = (double)s.length;
block:
    if (!s.started) { s.gain = gain; s.started = 1; }
    s.less = (s.volume > 0.063f) ? -0.8333f * log10f(s.volume) : 1.0f;
sample:
      float most = powf(10.0f,limit * 0.05f);
      float loud, peak, want, back;
      uint32_t now = s.pos & 511u;
      uint32_t old = (s.pos - (uint32_t)s.length) & 511u;
      s.gain += s.speed * (gain - s.gain);
      loud = powf(10.0f,s.gain * 0.05f);
      s.buffer[now * 2u] = left * loud;
      s.buffer[now * 2u + 1u] = right * loud;
      peak = fmaxf(fabsf(left),fabsf(right)) * loud;
      want = (peak > most) ? most / peak : 1.0f;
      /* down at once, held for as long as the sound waits, and then slowly up. the average of that
         time goes down evenly, and is there when the loud sample comes */
      back = s.smooth + (1.0f - expf(-1.0f / (release * 0.001f * sr))) * (1.0f - s.smooth);
      s.wants[now] = want;
      for (int i=1; i<=s.length; i++) want = fminf(want,s.wants[(s.pos - (uint32_t)i) & 511u]);
      s.smooth = fminf(want,back);
      s.sum += (double)s.smooth - (double)s.volumes[old];
      s.volumes[now] = s.smooth;
      s.volume = (float)(s.sum / (double)s.length);
      s.pos += 1u;
      left_out = s.buffer[old * 2u] * s.volume;
      right_out = s.buffer[old * 2u + 1u] * s.volume;
      dynamics_add(&s.past,peak,left_out,right_out,-20.0f * log10f(s.volume + 1e-6f),sr);
gfx:
    const float w = gfx_w, h = gfx_h;
    const float line = dynamics_y(limit,0,h,-30,12);
    int at = 0;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = (fabsf(mouse_y - line) < 8.0f) ? 1 : 2;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    dynamics_draw(gfx,&s.past,0,0,w,h,-30,12);
    dynamics_draw_less(gfx,&s.past,0,0,w,h,-30,12);
    dynamics_line(gfx,0,w,line,at == 1);
    dynamics_handle(gfx,w - 5.0f,line,at == 1);
    if (at == 1) dynamics_text(gfx,w - 14.0f,(line > 24.0f) ? line - 13.0f : line + 14.0f,w,limit,1,"dB limit");
    if (at == 2) dynamics_text(gfx,w - 14.0f,h - 12.0f,w,gain,1,"dB louder");
mouse:
    /* keep[0] is what is dragged, and keep[1] is where its value would be without any limits */
    if (mouse_begin) {
      mouse_keep[0] = (fabsf(mouse_y - dynamics_y(limit,0,gfx_h,-30,12)) < 8.0f) ? 1.0f : 2.0f;
      mouse_keep[1] = (mouse_keep[0] == 1.0f) ? limit : gain;
    }
    if (mouse_twice) {
      if (mouse_keep[0] == 1.0f) limit = -0.3f;
      if (mouse_keep[0] == 2.0f) gain = 0.0f;
      mouse_keep[0] = 0.0f;
    }
    else if (mouse_down && !mouse_begin) {
      mouse_keep[1] -= mouse_move_y * 42.0f / gfx_h * (mouse_shift ? 0.2f : 1.0f);
      if (mouse_keep[0] == 1.0f) limit = mouse_keep[1];
      if (mouse_keep[0] == 2.0f) gain = mouse_keep[1];
    }
