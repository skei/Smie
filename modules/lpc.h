// lpc, linear prediction: hears the shape of a sound, the way a throat and a mouth make it, and can take the shape away, or give it
// to another sound. nothing is late. write "uses fft lpc" in a module.
//
//   state:   lpc_sound voice;      what is listened to
//            lpc_shape shape;      a shape, that moves slowly to the newest one
//            lpc_filter bare;      one for each sound that goes through a shape
//   init:    lpc_start(&s.voice,sr);
//   sample:  if (lpc_hear(&s.voice,in)) {                        about 200 times each second
//              lpc_find(&s.voice,&s.shape,count,wide,size);      count: how many details, up to lpc_most. see lpc_count
//            }                                                   wide: how soft they are, in Hz. more than the pitch is best
//                                                                size: 1 as it is, 2 moves the shape up an octave, 0.5 down
//            lpc_move(&s.shape);                                 every sample, before the two below
//            x = lpc_take(&s.bare,&s.shape,in);                  without the shape: only the buzz of the voice, or the hiss
//            out = lpc_give(&s.full,&s.shape,x);                 with it. take and then give is the same as before
//
// s.shape.loud is how loud x is in the mean, and s.shape.level how loud the sound was. so noise that is as loud as s.shape.loud gives
// a whisper that is as loud as the voice. for a picture: float a[lpc_most + 1]; lpc_list(&s.shape,a);
// and then lpc_look(&s.shape,a,hz,sr) is how loud that frequency is.
// it can never howl, whatever the shapes are

enum { lpc_most = 128, lpc_every = 8 };

typedef struct {
  float    in[fft_most / 2];
  float    re[fft_most / 2];
  float    im[fft_most / 2];
  float    power[fft_most / 4 + 2];           // of each frequency, from the newest piece
  float    sr;
  float    high;                              // how much of it is above 3 kHz, 0 to 1. an s has much, and an a little
  int      size;
  int      count;
  unsigned pos;
} lpc_sound;

typedef struct {
  float k[lpc_most];                          // always between -1 and 1
  float want[lpc_most];
  float step[lpc_most];
  float loud, loud_want, loud_step;
  float level, level_want, level_step;
  int   most;                                 // how many of them are used
  int   left;                                 // steps
  int   wait;
} lpc_shape;

typedef struct {
  float past[lpc_most + 1];
} lpc_filter;

// a sensible number of details at this sample rate. detail is 0 to 1

static inline int lpc_count(float detail, float sr) {
  int count = (int)lroundf((10.0f + 50.0f * detail) * sr / 48000.0f);
  return (count < 6) ? 6 : (count > lpc_most) ? lpc_most : count;
}

static inline void lpc_start(lpc_sound* l, float sr) {
  memset(l,0,sizeof(*l));
  l->sr = sr;
  l->size = fft_size_for((int)(0.032f * sr));
  if (l->size > fft_most / 2) l->size = fft_most / 2;
}

static inline int lpc_hear(lpc_sound* l, float in) {
  l->in[l->pos++ & (fft_most / 2 - 1)] = in;
  if (++l->count < l->size / 4) return 0;
  l->count = 0;
  const int size = l->size, half = size / 2;
  for (int i=0; i<size; i++) {
    l->re[i] = l->in[(l->pos - (unsigned)size + (unsigned)i) & (fft_most / 2 - 1)] * fft_window(i,size);
    l->im[i] = 0.0f;
  }
  fft(l->re,l->im,size);
  float all = 0.0f, high = 0.0f;
  const int from = (int)(3000.0f * (float)size / l->sr);
  for (int i=0; i<=half; i++) {
    l->power[i] = l->re[i] * l->re[i] + l->im[i] * l->im[i];
    all += l->power[i];
    if (i >= from) high += l->power[i];
  }
  l->high = high / (all + 1e-9f);
  return 1;
}

static inline void lpc_find(lpc_sound* l, lpc_shape* shape, int count, float wide, float size) {
  const int full = l->size, half = full / 2;
  if (count > lpc_most) count = lpc_most;
  if (count > half - 1) count = half - 1;

  // from the power of each frequency to how much the sound looks like itself, a little later. the shape is moved on the way

  const int top = (int)(18000.0f * (float)full / l->sr);
  float before = 0.0f, after = 0.0f;
  for (int i=0; i<=half; i++) {
    const float at = (float)i / size;
    const int j = (int)at;
    const float part = at - (float)j;
    float x = (j < half) ? l->power[j] + part * (l->power[j + 1] - l->power[j]) : 0.0f;
    if (i > top) x = l->re[top];                                                 // nobody hears it, and an empty place there is hard for the numbers
    const float twice = ((i == 0) || (i == half)) ? 1.0f : 2.0f;
    before += twice * l->power[i];
    after += twice * x;
    l->re[i] = x;
    l->im[i] = 0.0f;
  }
  for (int i=1; i<half; i++) { l->re[full - i] = l->re[i]; l->im[full - i] = 0.0f; }
  fft_back(l->re,l->im,full);

  const float level = sqrtf(before / ((float)full * (float)full * 0.375f));      // 0.375 is what the window takes
  float want[lpc_most];
  double error = 1.0;
  memset(want,0,sizeof(want));
  if ((after > 0.0f) && (level > 1e-6f)) {
    double r[lpc_most + 1], a[lpc_most + 1], next[lpc_most + 1];
    const double soft = 6.283185307 * wide / l->sr;
    r[0] = 1.0 + 1e-5;
    for (int i=1; i<=count; i++) r[i] = l->re[i] / l->re[0] * exp(-0.5 * soft * soft * i * i);
    error = r[0];
    a[0] = 1.0;
    for (int m=1; m<=count; m++) {
      double sum = r[m];
      for (int i=1; i<m; i++) sum += a[i] * r[m - i];
      double k = -sum / error;
      if (!((k > -0.99999) && (k < 0.99999))) break;                             // the numbers are too small to go on
      for (int i=1; i<m; i++) next[i] = a[i] + k * a[m - i];
      for (int i=1; i<m; i++) a[i] = next[i];
      a[m] = k;
      error *= 1.0 - k * k;
      want[m - 1] = (float)k;
    }
  }
  const float loud = level * (float)sqrt(error);
  shape->left = (full / 4) / lpc_every;
  if (shape->left < 1) shape->left = 1;
  shape->wait = 0;
  if (count > shape->most) shape->most = count;                                  // fewer than before: the last ones go to 0
  const float part = 1.0f / (float)shape->left;
  for (int i=0; i<shape->most; i++) {
    shape->want[i] = want[i];
    shape->step[i] = (want[i] - shape->k[i]) * part;
  }
  shape->loud_want = loud;
  shape->loud_step = (loud - shape->loud) * part;
  shape->level_want = level;
  shape->level_step = (level - shape->level) * part;
}

static inline void lpc_move(lpc_shape* shape) {
  if (!shape->left || (++shape->wait < lpc_every)) return;
  shape->wait = 0;
  if (--shape->left == 0) {
    memcpy(shape->k,shape->want,sizeof(shape->k));
    shape->loud = shape->loud_want;
    shape->level = shape->level_want;
    return;
  }
  for (int i=0; i<shape->most; i++) shape->k[i] += shape->step[i];
  shape->loud += shape->loud_step;
  shape->level += shape->level_step;
}

static inline float lpc_take(lpc_filter* f, const lpc_shape* shape, float in) {
  float x = in, back = in;
  for (int i=0; i<shape->most; i++) {
    const float k = shape->k[i], past = f->past[i];
    f->past[i] = back;
    back = past + k * x;
    x += k * past;
  }
  return x;
}

static inline float lpc_give(lpc_filter* f, const lpc_shape* shape, float in) {
  float x = in;
  for (int i=shape->most-1; i>=0; i--) {
    const float k = shape->k[i], past = f->past[i];
    x -= k * past;
    f->past[i + 1] = past + k * x;
  }
  f->past[0] = x;
  return x;
}

// for a picture: make the list once, and then ask for as many frequencies as you like

static inline void lpc_list(const lpc_shape* shape, float* a) {
  float next[lpc_most + 1];
  a[0] = 1.0f;
  for (int m=1; m<=shape->most; m++) {
    const float k = shape->k[m - 1];
    for (int i=1; i<m; i++) next[i] = a[i] + k * a[m - i];
    for (int i=1; i<m; i++) a[i] = next[i];
    a[m] = k;
  }
}

static inline float lpc_look(const lpc_shape* shape, const float* a, float hz, float sr) {
  const double turn = 6.283185307179586 * hz / sr, c = cos(turn), d = -sin(turn);
  double re = 0.0, im = 0.0;
  for (int i=shape->most; i>=0; i--) {
    const double x = re * c - im * d + a[i];
    im = re * d + im * c;
    re = x;
  }
  return shape->loud / (float)sqrt(re * re + im * im + 1e-12);
}
