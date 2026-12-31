# echoes where each frequency has its own time. low frequencies are at the left, and the higher the line is, the later they come back. so a hit can
# fall apart into rain, or come back as a swarm. click for a point, drag it, and drag the line to bend it. shift moves each echo so many Hz from the one before it

module spectrum_echo
group spectrum
uses gfx widgets spectral spectral_look
main feedback shift mix
tail (feedback > 0.001f) ? time * (1.0f + 6.9f / -logf(feedback)) : time
values point_x 16 = 0 min 0 max 1
values point_y 16 = 0 min 0 max 1
values bend 16 = 0 min -1 max 1
values points 1 = 0 min 0 max 16                               # 0 is a straight line, from now to later
in spectrum left
in spectrum right
in param time = 0.8 min 0.05 max 2 unit s scale log            # at the top of the picture
in param feedback = 0.5 min 0 max 0.98
in param shift = 0 min -500 max 500 unit Hz
in param mix = 0.4 min 0 max 1
out spectrum left_out
out spectrum right_out
size 420 150
include:
    enum { spectrum_echo_room = 1048576 };
state:
    fft_spectrum made[2];
    spectral_look look;
    float re[2][spectrum_echo_room / 2], im[2][spectrum_echo_room / 2];       // all the last ones, one after the other
    int later[fft_most / 2 + 1];                               // how many of them ago, for each frequency
    int size;
    int at[2];
    float turn;
sample:
    const fft_spectrum* in[2] = { left, right };
    const fft_spectrum* any = left ? left : right;
    if (any) {
      const int half = any->size / 2, wide = half + 1, most = spectrum_echo_room / 2 / wide;
      if (any->size != s.size) {                               // another latency
        s.size = any->size;
        s.at[0] = s.at[1] = 0;
        memset(s.re,0,sizeof(s.re));
        memset(s.im,0,sizeof(s.im));
      }
      const float hz = sr / (float)any->size, longest = time * sr / (float)(any->size / 4);
      const widget_points p = widget_curve_get(point_x,point_y,bend,points[0]);
      for (int i=0; i<=half; i++) {
        const int frames = (int)(longest * widget_points_find(&p,0,widget_limit(spectral_place((float)i * hz))) + 0.5f);
        s.later[i] = (frames < 1) ? 1 : (frames < most) ? frames : most - 1;
      }

      // where an echo is moved to, and turned, as in spectrum_shift

      const float move = shift * (float)any->size / sr;
      s.turn += move * 0.25f;
      s.turn -= floorf(s.turn);
      const int whole = (int)floorf(move);
      const float part = move - (float)whole;
      float c = cosf(6.2831853f * s.turn), d = sinf(6.2831853f * s.turn);
      if (whole & 1) { c = -c; d = -d; }

      for (int j=0; j<2; j++) {
        if (!in[j]) continue;
        const int now = s.at[j];
        float* re = s.re[j];
        float* im = s.im[j];
        fft_spectrum* made = &s.made[j];
        made->size = in[j]->size;
        for (int i=0; i<=half; i++) {
          const int then = (now - s.later[i] + most) % most * wide + i;
          made->re[i] = re[then];
          made->im[i] = im[then];
        }
        for (int i=0; i<=half; i++) {
          float x = made->re[i], y = made->im[i];
          if (move != 0.0f) {
            const int from = i - whole;
            float a = 0.0f, b = 0.0f;
            if ((from >= 0) && (from <= half)) { a += made->re[from] * (1.0f - part); b += made->im[from] * (1.0f - part); }
            if ((from >= 1) && (from <= half + 1)) { a -= made->re[from - 1] * part; b -= made->im[from - 1] * part; }
            x = a * c - b * d;
            y = a * d + b * c;
          }
          re[now * wide + i] = in[j]->re[i] + x * feedback;
          im[now * wide + i] = in[j]->im[i] + y * feedback;
        }
        for (int i=0; i<=half; i++) {
          made->re[i] = in[j]->re[i] * (1.0f - mix) + made->re[i] * mix;
          made->im[i] = in[j]->im[i] * (1.0f - mix) + made->im[i] * mix;
        }
        s.at[j] = (now + 1) % most;
      }
      if (left) left_out = &s.made[0];
      if (right) right_out = &s.made[1];
      spectral_see(&s.look,left ? &s.made[0] : &s.made[1],sr);
    }
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 12.0f;
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? widget_curve_at(point_x,point_y,bend,points[0],0,mouse_x,mouse_y,6,6,w,h) : 0;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_bright,0.16f);
    spectral_draw(gfx,&s.look,6,6,w,h);
    spectral_grid(gfx,6,6,w,h);
    widget_curve_draw(gfx,point_x,point_y,bend,points[0],0,-1.0f,hot,6,6,w,h);
    if (mouse_over || mouse_down) {
      const float place = widget_limit((mouse_x - 6.0f) / w);
      const float y = widget_curve(point_x,point_y,bend,points[0],0,place);
      char text[48];
      snprintf(text,sizeof(text),"%.0f Hz, %.2f s",spectral_hz(place),y * time);
      widget_text(gfx,6.0f + w * place + 10.0f,6.0f + h * (1.0f - y) - 12.0f,gfx_w,text);
    }
mouse:
    float count = points[0];
    if (widget_curve_mouse(point_x,point_y,bend,&count,0,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_twice,mouse_shift,6,6,gfx_w - 12.0f,gfx_h - 12.0f)) points[0] = count;
