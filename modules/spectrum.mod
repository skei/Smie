# shows which frequencies there are, from 20 Hz to 20000 Hz. the top is 0 dB, and the bottom -90 dB

module spectrum
group look
uses fft
in signal in
out signal out            # the same as in
size 240 100
state:
    float buffer[4096];
    uint32_t pos;
sample:
    s.buffer[s.pos++ & 4095u] = in;
    out = in;
gfx:
    float re[2048], im[2048];
    uint32_t start = s.pos - 2048u;                           // read at once, because more sound comes in while this is drawn
    for (int i=0; i<2048; i++) {
      re[i] = s.buffer[(start + (uint32_t)i) & 4095u] * fft_window(i,2048);
      im[i] = 0.0f;
    }
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_width(1);
    for (int i=0; i<3; i++) {                                 // 100, 1000 and 10000 Hz
      float x = gfx_w * (0.69897f + (float)i) / 3.0f;
      gfx_theme(gfx_dim,0.3f);
      gfx_line(x,0,x,gfx_h);
      gfx_theme(gfx_dim,0.8f);
      gfx_text(x + 3.0f,10,9,-1,(i == 0) ? "100" : (i == 1) ? "1k" : "10k");
    }
    fft(re,im,2048);
    gfx_begin();
    gfx_move(0,gfx_h);
    for (int i=0; i<=(int)gfx_w; i+=2) {                      // the loudest between this point and the next
      float from = 20.0f * powf(1000.0f,(float)i / gfx_w) * 2048.0f / sr;
      float until = 20.0f * powf(1000.0f,(float)(i + 2) / gfx_w) * 2048.0f / sr;
      int first = (int)from;
      float part = from - (float)first;
      float loudest = 0.0f;
      if (first < 1023) loudest = (1.0f - part) * (re[first] * re[first] + im[first] * im[first]) + part * (re[first + 1] * re[first + 1] + im[first + 1] * im[first + 1]);
      for (int j=first+1; j<=(int)until && j<1024; j++) {
        float power = re[j] * re[j] + im[j] * im[j];
        if (power > loudest) loudest = power;
      }
      float db = 10.0f * log10f(loudest / (512.0f * 512.0f) + 1e-12f);
      if (db > 0.0f) db = 0.0f;
      if (db < -90.0f) db = -90.0f;
      gfx_to((float)i,gfx_h * db / -90.0f);
    }
    gfx_to(gfx_w,gfx_h);
    gfx_theme(gfx_accent,0.35f);
    gfx_fill();
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.2f);
    gfx_stroke();
