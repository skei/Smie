// analyzer: which frequencies there are, to put behind anything. for spectrum, equalizer, filter, the band_ modules, and your own.
// write "uses gfx analyzer" in a module. left is always 20 Hz, and right 20000 Hz
//
//   state:   analyzer_past past;
//   sample:  analyzer_add(&s.past,in);
//   gfx:     analyzer_lines(gfx,x,y,w,h);                                 lines at 100, 1000 and 10000 Hz
//            analyzer_shape(gfx,&s.past,sr,-84.0f,6.0f,1,x,y,w,h);        the sound. low and high are the dB at the bottom and at the top. the 1 lifts
//            gfx_theme(gfx_dim,0.4f);                                     it 3 dB for each octave up, so music is about flat. 0 shows it as it is
//            gfx_fill();                                                  the color is yours
//            gfx_stroke();                                                the line around it too, if you like
//
//   analyzer_freq(mouse_x,x,w) is the frequency at a place, and analyzer_x(hz,x,w) the place of a frequency
//
// uses: fft

typedef struct { float sound[4096]; uint32_t pos; } analyzer_past;

static inline void analyzer_add(analyzer_past* past, float in) { past->sound[past->pos++ & 4095u] = in; }

static inline float analyzer_freq(float at, float x, float w) { return 20.0f * powf(1000.0f,(at - x) / w); }
static inline float analyzer_x(float hz, float x, float w) { return x + w * log10f(hz / 20.0f) / 3.0f; }

static inline void analyzer_lines(const gfx_canvas* gfx, float x, float y, float w, float h) {
  gfx_width(1);
  for (int i=0; i<3; i++) {
    const float at = x + w * (0.69897f + (float)i) / 3.0f;
    gfx_theme(gfx_dim,0.25f);
    gfx_line(at,y,at,y + h);
    gfx_theme(gfx_dim,0.8f);
    gfx_text(at + 3.0f,y + 10.0f,9,-1,(i == 0) ? "100" : (i == 1) ? "1k" : "10k");
  }
}

static inline void analyzer_shape(const gfx_canvas* gfx, const analyzer_past* past, float sr, float low, float high, int is_lifted, float x, float y, float w, float h) {
  float re[2048], im[2048];
  const uint32_t start = past->pos - 2048u;                 // read at once, because more sound comes in while this is drawn
  for (int i=0; i<2048; i++) { re[i] = past->sound[(start + (uint32_t)i) & 4095u] * fft_window(i,2048); im[i] = 0.0f; }
  fft(re,im,2048);
  for (int i=0; i<1024; i++) re[i] = re[i] * re[i] + im[i] * im[i];
  gfx_begin();
  gfx_move(x,y + h);
  for (int i=0; i<=(int)w; i+=2) {                          // the loudest between this point and the next
    const float hz = analyzer_freq((float)i,0,w), from = hz * 2048.0f / sr, until = analyzer_freq((float)(i + 2),0,w) * 2048.0f / sr;
    const int first = (int)from;
    const float part = from - (float)first;
    float most = 0.0f;
    if (first < 1023) most = (1.0f - part) * re[first] + part * re[first + 1];
    for (int j=first+1; (j <= (int)until) && (j < 1024); j++) most = fmaxf(most,re[j]);
    const float db = 10.0f * log10f(most / (512.0f * 512.0f) * (is_lifted ? hz * 0.001f : 1.0f) + 1e-12f);
    gfx_to(x + (float)i,y + h * (1.0f - fminf(fmaxf((db - low) / (high - low),0.0f),1.0f)));
  }
  gfx_to(x + w,y + h);
}
