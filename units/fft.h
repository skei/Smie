// fft: splits sound into frequencies, and puts it together again.
// write "uses fft" in a module, and it can call what is here.
//
//   fft(re,im,size)                samples in re, and zeros in im. the size is 2, 4, 8, 16...
//                                  afterwards re[n] and im[n] are the frequency n * sr / size, up to n = size/2.
//                                  a sine with level 1, with fft_window, has a length of size/4 there
//   fft_back(re,im,size)           the opposite
//   fft_window(i,size)             makes the ends soft. multiply sample number i with it before fft()
//
// to change a sound while it plays, one sample at a time:
//
//   state:   fft_sound sound;
//   init:    fft_start(&s.sound,latency,sr);       and "latency 0.05 or 0.025 0.1" at the top of the module,
//                                                  or fft_start(&s.sound,0.05f,sr) and "latency 0.05"
//   sample:  if (fft_next(&s.sound,in,&out)) {     now and then there is a new spectrum
//              s.sound.re[n], s.sound.im[n]        change them, for n = 0 to s.sound.size/2
//              fft_finish(&s.sound);
//            }
//
// a pin with the type spectrum is a const fft_spectrum*. it points at a new one now and then, and is 0 in all the other
// samples. what comes in belongs to somebody else, so make your own, and send that:
//
//   state:   fft_spectrum made;
//   sample:  if (in) {
//              s.made.size = in->size;
//              s.made.re[n] = in->re[n] * 0.5f;     and im, for n = 0 to in->size/2
//              out = &s.made;
//            }
//
// longer time: finer frequencies, but later and less precise in time. the size follows the sample rate,
// so it sounds the same at all of them

enum { fft_most = 16384 };

// the two parts of it, for something that is so large that it has to be spread over some time: fft_order, and then fft_step for 2, 4, 8... size.
// each of them can also be done a little at a time: call the ones with _some with which = 0, 1, 2... until parts, in that order

static inline void fft_order_some(float* re, float* im, int size, int which, int parts) {
  int from = (int)((int64_t)size * which / parts), until = (int)((int64_t)size * (which + 1) / parts);
  int j = 0;
  for (int bit=1, other=size>>1; bit<size; bit<<=1, other>>=1) if (from & bit) j |= other;    // the number from, backwards
  for (int i=from; i<until; i++) {                          // the order it wants them in
    if (i < j) {
      float a = re[i], b = im[i];
      re[i] = re[j]; im[i] = im[j];
      re[j] = a;     im[j] = b;
    }
    int bit = size >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
  }
}

static inline void fft_step_some(float* re, float* im, int size, int part, int which, int parts) {
  double angle = 6.283185307179586 / part;
  double step_re = cos(angle), step_im = -sin(angle);
  double turn_re = 1.0, turn_im = 0.0;
  int groups = size / part, from = 0, until = size, first = 0, last = part / 2;
  if (groups >= parts) {                                    // some of the groups, or some of what is in each of them
    from = (int)((int64_t)groups * which / parts) * part;
    until = (int)((int64_t)groups * (which + 1) / parts) * part;
  }
  else {
    first = (int)((int64_t)(part / 2) * which / parts);
    last = (int)((int64_t)(part / 2) * (which + 1) / parts);
    if (first > 0) { turn_re = cos(angle * first); turn_im = -sin(angle * first); }
  }
  if (part <= 8) {                                          // few in each group, so it is faster the other way
    for (int k=first; k<last; k++) {
      float c = (float)turn_re, d = (float)turn_im;
      for (int i=from+k; i<until; i+=part) {
        int j = i + part / 2;
        float a = re[j] * c - im[j] * d;
        float b = re[j] * d + im[j] * c;
        re[j] = re[i] - a;
        im[j] = im[i] - b;
        re[i] += a;
        im[i] += b;
      }
      double next = turn_re * step_re - turn_im * step_im;
      turn_im = turn_re * step_im + turn_im * step_re;
      turn_re = next;
    }
    return;
  }
  for (int k=first; k<last; ) {
    float c[64], d[64];                                     // some at a time, so what is near is done together. it is much faster for the large ones
    int num = (last - k < 64) ? last - k : 64;
    for (int n=0; n<num; n++) {
      c[n] = (float)turn_re;
      d[n] = (float)turn_im;
      double next = turn_re * step_re - turn_im * step_im;
      turn_im = turn_re * step_im + turn_im * step_re;
      turn_re = next;
    }
    for (int i=from+k; i<until; i+=part) {
      float *re1 = re + i, *im1 = im + i, *re2 = re1 + part / 2, *im2 = im1 + part / 2;
      for (int n=0; n<num; n++) {
        float a = re2[n] * c[n] - im2[n] * d[n];
        float b = re2[n] * d[n] + im2[n] * c[n];
        re2[n] = re1[n] - a;
        im2[n] = im1[n] - b;
        re1[n] += a;
        im1[n] += b;
      }
    }
    k += num;
  }
}

static inline void fft_order(float* re, float* im, int size) { fft_order_some(re,im,size,0,1); }
static inline void fft_step(float* re, float* im, int size, int part) { fft_step_some(re,im,size,part,0,1); }

static inline void fft(float* re, float* im, int size) {
  fft_order(re,im,size);
  for (int part=2; part<=size; part*=2) fft_step(re,im,size,part);
}

static inline void fft_back(float* re, float* im, int size) {
  fft(im,re,size);
  for (int i=0; i<size; i++) { re[i] /= (float)size; im[i] /= (float)size; }
}

static inline float fft_window(int i, int size) {
  return 0.5f - 0.5f * cosf(6.2831853f * (float)i / (float)size);
}

//----------

typedef struct {
  float re[fft_most / 2 + 1];
  float im[fft_most / 2 + 1];
  int   size;                   // of the fft. the last one is number size/2
} fft_spectrum;

typedef struct {
  float re[fft_most];
  float im[fft_most];
  float in[fft_most];
  float out[fft_most * 2];      // what is made already, and not played yet
  int   size;                   // of the fft
  int   late;                   // samples
  int   count;
  unsigned pos;
} fft_sound;

// the largest one that is ready in so many samples

static inline int fft_size_for(int late) {
  int size = 16;
  while ((size * 2 <= late) && (size < fft_most)) size *= 2;
  return size;
}

static inline void fft_start(fft_sound* f, float seconds, float sr) {
  memset(f,0,sizeof(*f));
  f->late = (int)(seconds * sr);
  if (f->late < 16) f->late = 16;
  if (f->late > fft_most * 2 - 1) f->late = fft_most * 2 - 1;
  f->size = fft_size_for(f->late);
}

// for a module that gets a spectrum: how late the one that made it is, in seconds. 0 if the size isn't one of the usual

static inline float fft_find_late(int size, float sr) {
  for (float seconds=0.0125f; seconds<0.11f; seconds*=2.0f) if (fft_size_for((int)(seconds * sr)) == size) return seconds;
  return 0.0f;
}

// one sample in. 1 when there is a new spectrum in re and im. four of them overlap all the time

static inline int fft_put(fft_sound* f, float in) {
  f->in[f->pos++ & (fft_most - 1)] = in;
  if (++f->count < f->size / 4) return 0;
  f->count = 0;
  for (int i=0; i<f->size; i++) {
    f->re[i] = f->in[(f->pos - (unsigned)f->size + (unsigned)i) & (fft_most - 1)] * fft_window(i,f->size);
    f->im[i] = 0.0f;
  }
  fft(f->re,f->im,f->size);
  return 1;
}

// one sample out. before fft_put, or alone with f->pos++

static inline float fft_take(fft_sound* f) {
  float* now = &f->out[f->pos & (fft_most * 2 - 1)];
  float out = *now;
  *now = 0.0f;
  return out;
}

static inline int fft_next(fft_sound* f, float in, float* out) {
  *out = fft_take(f);
  return fft_put(f,in);
}

// the spectrum in re and im becomes sound

static inline void fft_finish(fft_sound* f) {
  int half = f->size / 2;
  f->im[0] = f->im[half] = 0.0f;
  for (int i=1; i<half; i++) {                              // the upper half is a mirror of the lower
    f->re[f->size - i] = f->re[i];
    f->im[f->size - i] = -f->im[i];
  }
  fft_back(f->re,f->im,f->size);
  unsigned from = f->pos + (unsigned)(f->late - f->size);
  for (int i=0; i<f->size; i++) f->out[(from + (unsigned)i) & (fft_most * 2 - 1)] += f->re[i] * fft_window(i,f->size) * (2.0f / 3.0f);
}
