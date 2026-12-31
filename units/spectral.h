// spectral: help for modules with a spectrum in and out. write "uses spectral" in a module.
// spectral_see and spectral_draw, to show it in a picture, are in the unit spectral_look
//
//   to move tones, each by itself. a tone is a top in the spectrum, with something on both sides that belongs to it
//     state:    spectral_tones tones; fft_spectrum made;
//     sample:   if (in) {
//                 int from = 0, until;  float hz;
//                 spectral_begin(&s.tones,in,&s.made);
//                 while (spectral_next(&s.tones,in,sr,&from,&until,&hz)) {        hz is the frequency of this one
//                   spectral_move(&s.tones,in,&s.made,sr,from,until,new_hz - hz);      moves it so many Hz
//                   from = until;
//                 }
//                 out = &s.made;
//               }
//
//   spectral_place(hz)           where a frequency is from 20 to 20000 Hz, 0 to 1, as the ear hears it. spectral_hz(place) is the opposite
//   spectral_random(&seed)       0 to 1. the seed is a uint32_t in state, that begins as something else than 0
//   spectral_power(in)           all of it together
//   spectral_scale(&made,x)      louder or softer

static inline float spectral_place(float hz) { return (hz > 20.0f) ? log10f(hz / 20.0f) / 3.0f : 0.0f; }
static inline float spectral_hz(float place) { return 20.0f * powf(1000.0f,place); }

static inline float spectral_random(uint32_t* seed) {
  *seed = *seed * 1664525u + 1013904223u;
  return (float)(*seed >> 8) / 16777216.0f;
}

static inline float spectral_power(const fft_spectrum* in) {
  float sum = 0.0f;
  for (int i=0; i<=in->size/2; i++) sum += in->re[i] * in->re[i] + in->im[i] * in->im[i];
  return sum;
}

static inline void spectral_scale(fft_spectrum* made, float x) {
  for (int i=0; i<=made->size/2; i++) { made->re[i] *= x; made->im[i] *= x; }
}

//---------- tones

typedef struct {
  float size[fft_most / 2 + 1];
  float last[fft_most / 2 + 1];         // the angles in the spectrum before this one, in rounds
  float turn[fft_most / 2 + 1];         // how far each frequency has been turned
} spectral_tones;

static inline void spectral_begin(spectral_tones* t, const fft_spectrum* in, fft_spectrum* made) {
  made->size = in->size;
  for (int i=0; i<=in->size/2; i++) {
    t->size[i] = in->re[i] * in->re[i] + in->im[i] * in->im[i];
    made->re[i] = made->im[i] = 0.0f;
  }
}

static inline int spectral_next(spectral_tones* t, const fft_spectrum* in, float sr, int* from, int* until, float* hz) {
  const int half = in->size / 2;
  if (*from > half) return 0;
  int top = *from;
  while ((top < half) && (t->size[top + 1] >= t->size[top])) top++;
  int end = top + 1;
  while ((end <= half) && (t->size[end] < t->size[end - 1])) end++;
  float more = atan2f(in->im[top],in->re[top]) / 6.2831853f - t->last[top] - (float)(top & 3) * 0.25f;      // it turns top/4 rounds from one spectrum to the next
  more -= floorf(more + 0.5f);
  *hz = ((float)top + more * 4.0f) * sr / (float)in->size;
  const float turn = t->turn[top];
  for (int i=*from; i<end; i++) {
    t->last[i] = atan2f(in->im[i],in->re[i]) / 6.2831853f;
    t->turn[i] = turn;
  }
  *until = end;
  return 1;
}

static inline void spectral_move(spectral_tones* t, const fft_spectrum* in, fft_spectrum* made, float sr, int from, int until, float hz) {
  const int half = in->size / 2;
  const float move = hz * (float)in->size / sr;
  float turn = t->turn[from] + move * 0.25f;
  turn -= floorf(turn);
  const int whole = (int)floorf(move);
  const float part = move - (float)whole;
  float c = cosf(6.2831853f * turn), d = sinf(6.2831853f * turn);
  if (whole & 1) { c = -c; d = -d; }
  for (int i=from; i<until; i++) {
    const float a = in->re[i] * c - in->im[i] * d, b = in->re[i] * d + in->im[i] * c;
    const int to = i + whole;                                 // between two of them: a part in each
    if ((to >= 0) && (to <= half)) { made->re[to] += a * (1.0f - part); made->im[to] += b * (1.0f - part); }
    if ((to >= -1) && (to < half)) { made->re[to + 1] -= a * part; made->im[to + 1] -= b * part; }
    t->turn[i] = turn;
  }
}
