// spectral_look: shows a spectrum in a picture, as loud as each part is, from 20 Hz at the left to 20000 Hz at the right.
// write "uses gfx spectral spectral_look" in a module.
//
//   state:    spectral_look look;
//   sample:   if (in) spectral_see(&s.look,in,sr);
//   gfx:      spectral_grid(gfx,x,y,w,h);                      lines at 100, 1000 and 10000 Hz
//             spectral_draw(gfx,&s.look,x,y,w,h);              fills it, with the color you have chosen

enum { spectral_bars = 128 };

typedef struct { float bars[spectral_bars]; } spectral_look;      // 0 is -80 dB, and 1 is 0 dB

static inline void spectral_see(spectral_look* look, const fft_spectrum* in, float sr) {
  const int half = in->size / 2;
  const float bins = (float)in->size / sr, full = 16.0f / ((float)in->size * (float)in->size);      // of a sine from -1 to 1
  const float fall = 2.0f * (float)(in->size / 4) / sr;                                            // it takes half a second from the top
  float until = 20.0f * bins;
  const float step = powf(1000.0f,1.0f / (float)spectral_bars);
  for (int i=0; i<spectral_bars; i++) {
    const float from = until;
    until *= step;
    int first = (int)from;
    float most = 0.0f;
    if (first < half) {                                       // low down there is less than one for each bar
      const float x = from - (float)first;
      most = (1.0f - x) * (in->re[first] * in->re[first] + in->im[first] * in->im[first]) + x * (in->re[first + 1] * in->re[first + 1] + in->im[first + 1] * in->im[first + 1]);
    }
    for (int j=first+1; (j<=(int)until) && (j<=half); j++) {
      const float power = in->re[j] * in->re[j] + in->im[j] * in->im[j];
      if (power > most) most = power;
    }
    float now = 1.0f + 10.0f * log10f(most * full + 1e-12f) / 80.0f;
    now = (now > 0.0f) ? ((now < 1.0f) ? now : 1.0f) : 0.0f;
    const float before = look->bars[i] - fall;
    look->bars[i] = (now > before) ? now : before;
  }
}

static inline void spectral_draw(const gfx_canvas* gfx, const spectral_look* look, float x, float y, float w, float h) {
  gfx_begin();
  gfx_move(x,y + h);
  for (int i=0; i<spectral_bars; i++) gfx_to(x + w * ((float)i + 0.5f) / (float)spectral_bars,y + h * (1.0f - look->bars[i]));
  gfx_to(x + w,y + h);
  gfx_fill();
}

static inline void spectral_grid(const gfx_canvas* gfx, float x, float y, float w, float h) {
  gfx_theme(gfx_dim,0.3f);
  gfx_width(1);
  for (int i=0; i<3; i++) {
    const float at = x + w * ((float)i + 0.69897f) / 3.0f;
    gfx_line(at,y,at,y + h);
    gfx_text(at + 3.0f,y + 9.0f,9,-1,(i == 0) ? "100" : (i == 1) ? "1k" : "10k");
  }
}
