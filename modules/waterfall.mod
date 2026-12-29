# which frequencies there are, as a landscape. the newest is in front, and it moves away. drag it to look from another side

module waterfall
group look
uses fft gfx
in signal in
in param turn = 0.08 min -0.5 max 0.5
in param tip = 0.35 min 0 max 1
in param color = 0.55 min 0 max 1
out signal out            # the same as in
size 260 150
state:
    float buffer[2048];
    float hill[40][64];
    float re[1024];
    float im[1024];
    uint32_t pos;
    uint32_t wait;
    uint32_t newest;
block:
    if (s.wait >= (uint32_t)(sr / 24.0f)) {                   // 24 times each second
      s.wait = 0;
      for (int i=0; i<1024; i++) {
        s.re[i] = s.buffer[(s.pos - 1024u + (uint32_t)i) & 2047u] * fft_window(i,1024);
        s.im[i] = 0.0f;
      }
      fft(s.re,s.im,1024);
      uint32_t next = (s.newest + 1u) % 40u;
      for (int i=0; i<64; i++) {                              // from 40 to 16000 Hz
        float from = 40.0f * powf(400.0f,(float)i / 64.0f) * 1024.0f / sr;
        float until = 40.0f * powf(400.0f,(float)(i + 1) / 64.0f) * 1024.0f / sr;
        int first = (int)from;
        float part = from - (float)first;
        float most = hypotf(s.re[first],s.im[first]) * (1.0f - part) + hypotf(s.re[first + 1],s.im[first + 1]) * part;
        for (int j=first+1; (j < (int)until) && (j < 512); j++) most = fmaxf(most,hypotf(s.re[j],s.im[j]));
        float db = 20.0f * log10f(most / 256.0f + 1e-9f);
        db = db / 70.0f + 1.0f + (float)i * 0.003f;           // high ones are weaker
        s.hill[next][i] = (db > 0.0f) ? ((db < 1.2f) ? db : 1.2f) : 0.0f;
      }
      s.newest = next;
    }
sample:
    s.buffer[s.pos++ & 2047u] = in;
    s.wait++;
    out = in;
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_box(0,0,gfx_w,gfx_h,4);
    gfx_clip(0,0,gfx_w,gfx_h);
    gfx_view view = gfx_look(gfx_w * 0.5f,gfx_h * 0.54f,((gfx_w < gfx_h * 1.7f) ? gfx_w : gfx_h * 1.7f) * 0.36f,turn * 3.0f,0.15f + tip);
    uint32_t newest = s.newest;
    for (int i=39; i>=0; i--) {                               // the ones far away first
      const float* hill = s.hill[(newest + 40u - (uint32_t)i) % 40u];
      float z = -1.0f + 2.4f * (float)i / 39.0f, fade = 1.0f - 0.85f * (float)i / 39.0f;
      gfx_place left = gfx_point_3d(&view,-1.0f,-0.02f,z), right = gfx_point_3d(&view,1.0f,-0.02f,z);
      gfx_begin();
      gfx_move(left.x,left.y);
      for (int j=0; j<64; j++) {
        gfx_place at = gfx_point_3d(&view,(float)j / 31.5f - 1.0f,hill[j] * 0.55f,z);
        gfx_to(at.x,at.y);
      }
      gfx_to(right.x,right.y);
      gfx_theme(gfx_back,1.0f);                               // it hides what is behind it
      gfx_fill();
      gfx_hue(color + 0.35f * (float)i / 39.0f,0.7f,1.0f,fade);
      gfx_width(0.6f + 0.9f * fade);
      gfx_stroke();
    }
mouse:
    turn += mouse_move_x / gfx_w;
    tip += mouse_move_y / gfx_h;
