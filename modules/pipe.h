/* pipe: a sound that goes through a pipe, or along a string, for modules that are made like real instruments.
   write "uses pipe" in a module. pipe.mod, bowed_string.mod, clarinet.mod, flute.mod and brass.mod use it.

     state:   pipe_line line;
     sample:  float x = pipe_read(&s.line,length);     what was written so many samples ago, also between two samples. at least 2
              pipe_write(&s.line,in);                  once for each sample, after reading

     pipe_low(&s.low,x,pole)        takes away the high part, like the air and the walls do
     pipe_pole(hz,sr)               the pole for it, from where the high part begins
     pipe_wait(pole,hz,sr)          how many samples late it is at this frequency. take it from the length, and it is in tune
     pipe_no_dc(&s.dc,x,sr)         takes away what doesn't move
     pipe_noise(&s.seed)            -1 to 1 */

enum { pipe_most = 16384 };

typedef struct {
  float buffer[pipe_most];
  uint32_t pos;
} pipe_line;

static inline float pipe_read(const pipe_line* p, float length) {
  if (!(length > 2.0f)) length = 2.0f;
  if (length > (float)(pipe_most - 4)) length = (float)(pipe_most - 4);
  uint32_t whole = (uint32_t)length;
  uint32_t at = p->pos - whole - 1u;
  float x = 1.0f - (length - (float)whole);                 /* between two samples, looking at four of them */
  float y0 = p->buffer[(at - 1u) & (pipe_most - 1u)];
  float y1 = p->buffer[at & (pipe_most - 1u)];
  float y2 = p->buffer[(at + 1u) & (pipe_most - 1u)];
  float y3 = p->buffer[(at + 2u) & (pipe_most - 1u)];
  float c1 = 0.5f * (y2 - y0);
  float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
  float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
  return ((c3 * x + c2) * x + c1) * x + y1;
}

static inline void pipe_write(pipe_line* p, float in) {
  p->buffer[p->pos++ & (pipe_most - 1u)] = fminf(fmaxf(in,-8.0f),8.0f);        /* in a loop with others, it could grow forever */
}

static inline float pipe_pole(float hz, float sr) { return expf(-6.2831853f * fminf(hz,0.45f * sr) / sr); }

static inline float pipe_low(float* low, float in, float pole) { return *low = in + pole * (*low - in); }

static inline float pipe_wait(float pole, float hz, float sr) {
  float w = 6.2831853f * hz / sr;
  return atan2f(pole * sinf(w),1.0f - pole * cosf(w)) / w;
}

static inline float pipe_no_dc(float* dc, float in, float sr) {
  float out = in - *dc;
  *dc += out * 60.0f / sr;
  return out;
}

static inline float pipe_noise(uint32_t* seed) {
  *seed = *seed * 1664525u + 1013904223u;
  return (float)(*seed >> 8) / 8388608.0f - 1.0f;
}

/* a length that doesn't jump when it is changed */

static inline void pipe_glide(float* length, float want, float sr) {
  *length = (*length <= 0.0f) ? want : *length + (want - *length) * fminf(200.0f / sr,1.0f);
}
