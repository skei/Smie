/* convolve: one sound goes through another, and the other can change all the time. each sample that comes in starts the whole other
   sound again. convolution.mod does the same with one that never changes, and is not late.
   write "uses fft convolve" in a module. convolution_move.mod and convolution_live.mod use it.

     state:   convolve c;
     sample:  if (convolve_next(&s.c,left,right,sr) == convolve_fill) {
                fill s.c.re (left) and s.c.im (right) with convolve_size samples, from s.c.part * convolve_size in the other sound
              }
              left = s.c.left; right = s.c.right;         as loud as what came in

   say convolve_change(&s.c,seconds,sr) when all of it has to be filled again, and how long it is. it takes about a quarter of a second,
   some at a time. or convolve_change_part(&s.c,part) for one of them.

   what comes in is cut in pieces that go over in each other, so when the other sound changes, it doesn't click.
   it comes out convolve_late samples later */

enum { convolve_size = 512, convolve_most = 384, convolve_fft = convolve_size * 4, convolve_bins = convolve_size * 2 + 1,
       convolve_late = convolve_size * 3, convolve_steps = 16, convolve_nothing = 0, convolve_fill = 1 };

typedef struct { float re[2][convolve_bins], im[2][convolve_bins]; } convolve_part;

typedef struct {
  convolve_part sound[convolve_most];           /* what has come in, newest at newest */
  convolve_part other[convolve_most];
  convolve_part sum;
  float power[convolve_most];                   /* of the other sound */
  uint8_t change[convolve_most];
  float in[2][convolve_size * 2];
  float out[2][convolve_fft];
  float re[convolve_fft], im[convolve_fft];     /* what is filled in */
  float work_re[convolve_fft], work_im[convolve_fft];
  float left, right;
  float gain;
  int count;                                    /* parts of the other sound */
  int newest, pos, done;
  int part, look, is_filled;
  uint32_t start;                               /* in out */
} convolve;

static inline void convolve_change_part(convolve* c, int part) { if ((part >= 0) && (part < convolve_most)) c->change[part] = 1; }

static inline void convolve_change(convolve* c, float seconds, float sr) {
  int count = (int)ceilf(seconds * sr / convolve_size);
  c->count = (count < 1) ? 1 : (count > convolve_most) ? convolve_most : count;
  for (int i=0; i<convolve_most; i++) c->change[i] = (i < c->count);
}

static inline int convolve_is_changing(const convolve* c) {
  for (int i=0; i<c->count; i++) if (c->change[i]) return 1;
  return 0;
}

static inline void convolve_split(const float* re, const float* im, convolve_part* to) {     /* left + i * right becomes two */
  for (int i=0; i<convolve_bins; i++) {
    int j = (convolve_fft - i) & (convolve_fft - 1);
    to->re[0][i] = 0.5f * (re[i] + re[j]);
    to->im[0][i] = 0.5f * (im[i] - im[j]);
    to->re[1][i] = 0.5f * (im[i] + im[j]);
    to->im[1][i] = 0.5f * (re[j] - re[i]);
  }
}

static inline void convolve_begin(convolve* c) {            /* a new piece of what comes in */
  c->newest = (c->newest + 1) % convolve_most;
  memset(c->work_re,0,sizeof(c->work_re));
  memset(c->work_im,0,sizeof(c->work_im));
  for (int i=0; i<convolve_size*2; i++) {
    float w = 0.5f - 0.5f * cosf(3.14159265f * (float)i / convolve_size);
    c->work_re[i] = c->in[0][i] * w;
    c->work_im[i] = c->in[1][i] * w;
  }
  for (int i=0; i<2; i++) memcpy(c->in[i],&c->in[i][convolve_size],sizeof(float) * convolve_size);
  fft(c->work_re,c->work_im,convolve_fft);
  convolve_split(c->work_re,c->work_im,&c->sound[c->newest]);
  memset(&c->sum,0,sizeof(c->sum));
  c->done = 0;
}

/* this is most of the work, so gcc is asked to do four at a time */

__attribute__((optimize("O3"))) static void convolve_multiply(float* restrict re, float* restrict im, const float* restrict a_re,
    const float* restrict a_im, const float* restrict b_re, const float* restrict b_im) {
  for (int i=0; i<convolve_bins; i++) {
    re[i] += a_re[i] * b_re[i] - a_im[i] * b_im[i];
    im[i] += a_re[i] * b_im[i] + a_im[i] * b_re[i];
  }
}

static inline void convolve_add(convolve* c, int until) {
  for (; c->done<until; c->done++) {
    const convolve_part* a = &c->sound[(c->newest - c->done + convolve_most) % convolve_most];
    const convolve_part* b = &c->other[c->done];
    if (c->power[c->done] <= 0.0f) continue;
    for (int k=0; k<2; k++) convolve_multiply(c->sum.re[k],c->sum.im[k],a->re[k],a->im[k],b->re[k],b->im[k]);
  }
}

static inline void convolve_end(convolve* c, float sr) {    /* and out, from where the next piece begins */
  float power = 0.0f;
  for (int i=0; i<c->count; i++) power += c->power[i];
  float gain = (power > 1e-9f) ? 1.0f / sqrtf(power * sr / 44100.0f) : 0.0f;
  float old = c->gain;
  c->gain = ((old <= 0.0f) || (gain < old)) ? gain : old + 0.1f * (gain - old);
  for (int i=0; i<convolve_bins; i++) {
    int j = (convolve_fft - i) & (convolve_fft - 1);
    float a = c->sum.re[0][i], b = c->sum.im[0][i], d = c->sum.re[1][i], e = c->sum.im[1][i];
    c->work_re[i] = a - e; c->work_im[i] = b + d;
    c->work_re[j] = a + e; c->work_im[j] = d - b;
  }
  fft_back(c->work_re,c->work_im,convolve_fft);
  for (int i=0; i<convolve_size*3; i++) {
    uint32_t at = (c->start + (uint32_t)(convolve_size + i)) & (convolve_fft - 1);
    c->out[0][at] += c->work_re[i] * c->gain;
    c->out[1][at] += c->work_im[i] * c->gain;
  }
}

static inline int convolve_next(convolve* c, float left, float right, float sr) {
  if (c->is_filled) {                                       /* the module has done it now */
    float power = 0.0f;
    c->is_filled = 0;
    for (int i=0; i<convolve_size; i++) power += 0.5f * (c->re[i] * c->re[i] + c->im[i] * c->im[i]);
    fft(c->re,c->im,convolve_fft);
    convolve_split(c->re,c->im,&c->other[c->part]);
    c->power[c->part] = power;
  }
  uint32_t at = (c->start + (uint32_t)c->pos) & (convolve_fft - 1);
  c->left = c->out[0][at];
  c->right = c->out[1][at];
  c->out[0][at] = c->out[1][at] = 0.0f;
  c->in[0][convolve_size + c->pos] = left;
  c->in[1][convolve_size + c->pos] = right;
  c->pos++;
  if (c->pos & (convolve_size / convolve_steps - 1)) return convolve_nothing;
  int step = c->pos / (convolve_size / convolve_steps);
  if (step == convolve_steps) {
    c->pos = 0;
    c->start += convolve_size;
    convolve_begin(c);
    return convolve_nothing;
  }
  if (step == convolve_steps - 1) {
    convolve_end(c,sr);
    return convolve_nothing;
  }
  convolve_add(c,(c->count * step + convolve_steps - 3) / (convolve_steps - 2));
  for (int i=0; i<c->count; i++) {                          /* the next one that has changed */
    if (++c->look >= c->count) c->look = 0;
    if (!c->change[c->look]) continue;
    c->change[c->look] = 0;
    c->part = c->look;
    c->is_filled = 1;
    memset(c->re,0,sizeof(c->re));
    memset(c->im,0,sizeof(c->im));
    return convolve_fill;
  }
  return convolve_nothing;
}
