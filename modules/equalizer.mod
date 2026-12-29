# an equalizer to drag in: each dot is a part of the sound. sideways is where, and up is louder. turn the wheel over one of
# the three in the middle, or drag it with ctrl, to make it wider or narrower. the two at the sides take away what is
# outside of them. behind the curve is the sound as it comes out. a double-click takes a dot back

module equalizer
group filters
uses dynamics fft
main low middle high
in signal left
in signal right = left
in param low_cut = 20 min 20 max 2000 unit Hz scale log             # 20 is off
in param low = 0 min -18 max 18 unit dB                             # everything below low_freq
in param low_freq = 90 min 20 max 2000 unit Hz scale log
in param body = 0 min -18 max 18 unit dB
in param body_freq = 300 min 20 max 20000 unit Hz scale log
in param body_width = 1.5 min 0.1 max 5 scale log                   # in octaves
in param middle = 0 min -18 max 18 unit dB
in param middle_freq = 1000 min 20 max 20000 unit Hz scale log
in param middle_width = 1.5 min 0.1 max 5 scale log
in param bright = 0 min -18 max 18 unit dB
in param bright_freq = 3500 min 20 max 20000 unit Hz scale log
in param bright_width = 1.5 min 0.1 max 5 scale log
in param high = 0 min -18 max 18 unit dB                            # everything above high_freq
in param high_freq = 9000 min 500 max 20000 unit Hz scale log
in param high_cut = 20000 min 500 max 20000 unit Hz scale log       # 20000 is off
out signal left_out
out signal right_out
size 420 200
include:
    /* seven state variable filters after each other. a filter is five numbers: how high, how narrow, and how much of what
       comes in, of the band and of the low part that goes out */
    enum { equalizer_bands = 7 };
    typedef struct { float g, k, in, band, low; } equalizer_filter;
    static float equalizer_tan(float freq, float sr) { return tanf(3.14159265f * ((freq < 0.48f * sr) ? freq : 0.48f * sr) / sr); }
    static equalizer_filter equalizer_make(int kind, float db, float freq, float width, float sr) {     /* kind: 0 below, 1 around, 2 above, 3 takes away below, 4 above */
      const float a = powf(10.0f,db * 0.025f), k = 1.41421356f;
      equalizer_filter f = { equalizer_tan(freq,sr), k, 1.0f, 0.0f, 0.0f };
      if (kind == 0) { f.g /= sqrtf(a); f.band = k * (a - 1.0f); f.low = a * a - 1.0f; }
      if (kind == 1) { f.k = 2.0f * sinhf(0.34657359f * width) / a; f.band = f.k * (a * a - 1.0f); }
      if (kind == 2) { f.g *= sqrtf(a); f.in = a * a; f.band = k * (1.0f - a) * a; f.low = 1.0f - a * a; }
      if ((kind == 3) && (freq > 20.5f)) { f.band = -k; f.low = -1.0f; }
      if ((kind == 4) && (freq < 19500.0f)) { f.in = 0.0f; f.low = 1.0f; }
      return f;
    }
    static float equalizer_db(const equalizer_filter* f, float freq, float sr) {       /* how loud it makes one frequency */
      const float w = equalizer_tan(freq,sr) / f->g, one = 1.0f - w * w, narrow = f->k * w;
      const float up_real = f->in * one + f->low, up_side = f->in * narrow + f->band * w;
      return 10.0f * log10f((up_real * up_real + up_side * up_side) / (one * one + narrow * narrow) + 1e-9f);
    }
    static float equalizer_x(float freq, float w) { return w * log10f(freq / 20.0f) / 3.0f; }
    static float equalizer_freq(float x, float w) { return 20.0f * powf(1000.0f,x / w); }
    static float equalizer_y(float db, float h) { return h * (0.5f - db / 48.0f); }
    static void equalizer_all(equalizer_filter* f, const float* db, const float* freq, const float* width, float sr) {
      const int kinds[equalizer_bands] = { 3, 0, 1, 1, 1, 2, 4 };
      for (int i=0; i<equalizer_bands; i++) f[i] = equalizer_make(kinds[i],db[i],freq[i],width[i],sr);
    }
    static int equalizer_at(float x, float y, float w, float h, const float* db, const float* freq) {  /* 1 to 7, or 0. the nearest dot, also when the mouse is far above or below it */
      float best = 1e9f;
      int at = 0;
      for (int i=0; i<equalizer_bands; i++) {
        const float dx = x - fminf(fmaxf(equalizer_x(freq[i],w),6.0f),w - 6.0f), dy = y - equalizer_y(db[i],h), away = hypotf(dx,dy * 0.3f);
        if ((away < best) && (fabsf(dx) < 24.0f)) { best = away; at = i + 1; }
      }
      return at;
    }
state:
    equalizer_filter want[equalizer_bands];
    equalizer_filter now[equalizer_bands];         // follows it in about 5 ms, so nothing clicks
    float memory[2][equalizer_bands][2];
    float speed;
    int started;
    float buffer[4096];                            // what comes out, for the picture
    uint32_t pos;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    const float db[] = { 0, low, body, middle, bright, high, 0 };
    const float freq[] = { low_cut, low_freq, body_freq, middle_freq, bright_freq, high_freq, high_cut };
    const float width[] = { 1, 1, body_width, middle_width, bright_width, 1, 1 };
    equalizer_all(s.want,db,freq,width,sr);
    if (!s.started) { memcpy(s.now,s.want,sizeof(s.now)); s.started = 1; }
sample:
    float sound[2] = { left, right };
    for (int i=0; i<equalizer_bands; i++) {
      equalizer_filter* f = &s.now[i];
      const equalizer_filter* to = &s.want[i];
      f->g += s.speed * (to->g - f->g);
      f->k += s.speed * (to->k - f->k);
      f->in += s.speed * (to->in - f->in);
      f->band += s.speed * (to->band - f->band);
      f->low += s.speed * (to->low - f->low);
      const float a = 1.0f / (1.0f + f->g * (f->g + f->k));
      for (int j=0; j<2; j++) {
        float* z = s.memory[j][i];
        const float over = sound[j] - z[1];
        const float band = a * (z[0] + f->g * over);
        const float bottom = z[1] + f->g * band;
        z[0] = 2.0f * band - z[0];
        z[1] = 2.0f * bottom - z[1];
        sound[j] = f->in * sound[j] + f->band * band + f->low * bottom;
      }
    }
    left_out = sound[0];
    right_out = sound[1];
    s.buffer[s.pos++ & 4095u] = 0.5f * (sound[0] + sound[1]);
gfx:
    const float w = gfx_w, h = gfx_h;
    const float db[] = { 0, low, body, middle, bright, high, 0 };
    const float freq[] = { low_cut, low_freq, body_freq, middle_freq, bright_freq, high_freq, high_cut };
    const float width[] = { 1, 1, body_width, middle_width, bright_width, 1, 1 };
    equalizer_filter f[equalizer_bands];
    float re[2048], im[2048];
    const uint32_t start = s.pos - 2048u;
    int at = 0;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = equalizer_at(mouse_x,mouse_y,w,h,db,freq);
    equalizer_all(f,db,freq,width,sr);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    gfx_width(1);
    for (int i=0; i<3; i++) {                                 // 100, 1000 and 10000 Hz
      const float x = w * (0.69897f + (float)i) / 3.0f;
      gfx_theme(gfx_dim,0.25f);
      gfx_line(x,0,x,h);
      gfx_theme(gfx_dim,0.8f);
      gfx_text(x + 3.0f,10,9,-1,(i == 0) ? "100" : (i == 1) ? "1k" : "10k");
    }
    for (int i=-1; i<=1; i++) {                               // 12, 0 and -12 dB
      gfx_theme(gfx_dim,i ? 0.15f : 0.4f);
      gfx_line(0,equalizer_y((float)i * 12.0f,h),w,equalizer_y((float)i * 12.0f,h));
    }
    for (int i=0; i<2048; i++) { re[i] = s.buffer[(start + (uint32_t)i) & 4095u] * fft_window(i,2048); im[i] = 0.0f; }
    fft(re,im,2048);
    gfx_begin();
    gfx_move(0,h);
    for (int i=0; i<=(int)w; i+=2) {                          // the loudest between this point and the next. 3 dB higher for each octave up, so music is about flat
      const float hz = equalizer_freq((float)i,w), from = hz * 2048.0f / sr, until = equalizer_freq((float)(i + 2),w) * 2048.0f / sr;
      const int first = (int)from;
      const float part = from - (float)first;
      float loudest = 0.0f;
      if (first < 1023) loudest = (1.0f - part) * (re[first] * re[first] + im[first] * im[first]) + part * (re[first + 1] * re[first + 1] + im[first + 1] * im[first + 1]);
      for (int j=first+1; (j <= (int)until) && (j < 1024); j++) loudest = fmaxf(loudest,re[j] * re[j] + im[j] * im[j]);
      const float loud = 10.0f * log10f(loudest / (512.0f * 512.0f) * hz * 0.001f + 1e-12f);
      gfx_to((float)i,dynamics_y(loud,0,h,-84,6));
    }
    gfx_to(w,h);
    gfx_theme(gfx_dim,0.4f);
    gfx_fill();
    if (at) {                                                 // what this dot does alone
      gfx_begin();
      gfx_move(0,equalizer_y(0,h));
      for (int i=0; i<=(int)w; i+=2) gfx_to((float)i,equalizer_y(equalizer_db(&f[at - 1],equalizer_freq((float)i,w),sr),h));
      gfx_to(w,equalizer_y(0,h));
      gfx_theme(gfx_second,0.3f);
      gfx_fill();
    }
    gfx_push();
    gfx_clip(0,0,w,h);
    gfx_begin();
    for (int i=0; i<=(int)w; i+=2) {
      float sum = 0.0f;
      for (int j=0; j<equalizer_bands; j++) sum += equalizer_db(&f[j],equalizer_freq((float)i,w),sr);
      gfx_to((float)i,equalizer_y(fmaxf(sum,-60.0f),h));
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(2);
    gfx_stroke();
    gfx_pop();
    for (int i=0; i<equalizer_bands; i++) dynamics_handle(gfx,fminf(fmaxf(equalizer_x(freq[i],w),6.0f),w - 6.0f),equalizer_y(db[i],h),at == i + 1);
    if (at) {
      const float hz = freq[at - 1], right_side = equalizer_x(hz,w) + 45.0f;
      const float y = equalizer_y(db[at - 1],h), first = (y > 48.0f) ? y - 34.0f : y + 18.0f;
      dynamics_text(gfx,right_side,first,w,(hz < 1000.0f) ? hz : hz * 0.001f,(hz < 1000.0f) ? 0 : 2,(hz < 1000.0f) ? "Hz" : "kHz");
      if ((at > 1) && (at < 7)) dynamics_text(gfx,right_side,first + 17.0f,w,db[at - 1],1,"dB");
      if ((at > 2) && (at < 6)) dynamics_text(gfx,right_side,(y > 48.0f) ? first - 17.0f : first + 34.0f,w,width[at - 1],1,"octaves");
    }
mouse:
    /* keep[0] is the dot, and the rest is where it would be without any limits: x, y, and the width as a logarithm */
    const float w = gfx_w, h = gfx_h, much = mouse_shift ? 0.2f : 1.0f;
    float db[] = { 0, low, body, middle, bright, high, 0 };
    float freq[] = { low_cut, low_freq, body_freq, middle_freq, bright_freq, high_freq, high_cut };
    float width[] = { 1, 1, body_width, middle_width, bright_width, 1, 1 };
    const float usual_freq[] = { 20, 90, 300, 1000, 3500, 9000, 20000 };
    if (mouse_begin || (mouse_wheel != 0.0f)) {
      mouse_keep[0] = (float)equalizer_at(mouse_x,mouse_y,w,h,db,freq);
      const int i = (int)mouse_keep[0] - 1;
      if (i >= 0) { mouse_keep[1] = equalizer_x(freq[i],w); mouse_keep[2] = db[i]; mouse_keep[3] = logf(width[i]); }
    }
    const int i = (int)mouse_keep[0] - 1;
    if (i >= 0) {
      if (mouse_twice) { db[i] = 0.0f; freq[i] = usual_freq[i]; width[i] = 1.5f; mouse_keep[0] = 0.0f; }
      else if (mouse_wheel != 0.0f) width[i] = expf(mouse_keep[3] + 0.12f * mouse_wheel);
      else if (mouse_down && mouse_ctrl) width[i] = expf(mouse_keep[3] -= mouse_move_y * 0.02f * much);
      else if (mouse_down && !mouse_begin) {
        freq[i] = equalizer_freq(mouse_keep[1] += mouse_move_x * much,w);
        db[i] = mouse_keep[2] -= mouse_move_y * 48.0f / h * much;
      }
      if ((i > 0) && (i < 6) && (fabsf(db[i]) < 0.35f) && !mouse_shift) db[i] = 0.0f;       // it is easy to find 0 again
      if (i == 0) low_cut = freq[0];
      if (i == 1) { low = db[1]; low_freq = freq[1]; }
      if (i == 2) { body = db[2]; body_freq = freq[2]; body_width = width[2]; }
      if (i == 3) { middle = db[3]; middle_freq = freq[3]; middle_width = width[3]; }
      if (i == 4) { bright = db[4]; bright_freq = freq[4]; bright_width = width[4]; }
      if (i == 5) { high = db[5]; high_freq = freq[5]; }
      if (i == 6) high_cut = freq[6];
    }
