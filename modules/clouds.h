/* clouds: sound without a beginning. a long piece of sound becomes frequencies, each of them is turned by chance, and then it is only
   a cloud with the same color. two clouds overlap all the time. after the idea in paulstretch, by Paul Nasca.
   write "uses fft clouds" in a module. paulstretch.mod, stretch.mod and padsynth.mod use it.

     state:   clouds c;
     init:    clouds_start(&s.c);
     sample:  switch (clouds_next(&s.c,seconds,sr)) {
                case clouds_begin:   a new cloud begins: decide where it is from. s.c.size is how many samples
                case clouds_fill:    fill s.c.re (left) and s.c.im (right), from s.c.from until s.c.until
              }
              left = clouds_left(&s.c); right = clouds_right(&s.c);

   if the frequencies are made and not heard, set s.c.is_made = 1 in init, and fill s.c.level[n] instead, for the frequency
   n * sr / s.c.size, from s.c.from until s.c.until. a tone with level 1 is as loud as a sine: the sum of level * level is 1.

   s.c.wide: 0 = the sides are turned together, 1 = each by itself.
   the work is spread over time, a little in some of the samples, because it is a lot */

enum { clouds_most = 32768, clouds_nothing = 0, clouds_begin = 1, clouds_fill = 2 };

typedef struct {
  float re[clouds_most], im[clouds_most];               /* the one that is being made */
  float left[clouds_most], right[clouds_most];          /* the one that is heard */
  float old_left[clouds_most / 2], old_right[clouds_most / 2];     /* and the end of the one before */
  float level[clouds_most / 2 + 1];
  int size, heard_size, old_size;
  int from, until;
  int step;             /* of the work */
  int wait;
  int at;               /* in the one that is heard */
  int is_heard, is_made;
  float wide;
  float rest_left, rest_right;      /* what was heard when it was started again. fades quickly, so it doesn't click */
  uint32_t seed;
} clouds;

static inline float clouds_chance(uint32_t* seed) {     /* 0 to 1 */
  *seed = *seed * 1664525u + 1013904223u;
  return (float)(*seed >> 8) / 16777216.0f;
}

static inline float clouds_mix(const clouds* c, const float* now, const float* old) {
  if (!c->is_heard) return 0.0f;
  int fade = ((c->old_size > 0) && (c->old_size < c->heard_size)) ? c->old_size / 2 : c->heard_size / 2;      /* the shortest of them */
  float out = now[c->at & (clouds_most - 1)];
  if (c->at >= fade) return out;
  float x = 1.5707963f * (float)c->at / (float)fade;
  return out * sinf(x) + (c->old_size ? old[c->at] * cosf(x) : 0.0f);
}

static inline float clouds_left(const clouds* c) { return clouds_mix(c,c->left,c->old_left) + c->rest_left; }
static inline float clouds_right(const clouds* c) { return clouds_mix(c,c->right,c->old_right) + c->rest_right; }

static inline void clouds_start(clouds* c) {
  float left = clouds_left(c), right = clouds_right(c);
  int made = c->is_made;
  uint32_t seed = c->seed;
  memset(c,0,sizeof(*c));
  c->is_made = made;
  c->seed = seed + 1u;
  c->wide = 1.0f;
  c->rest_left = left;
  c->rest_right = right;
}

/* the frequencies from a to b are turned */

static inline void clouds_turn(clouds* c, int a, int b) {
  int mask = c->size - 1;
  for (int i=a; i<b; i++) {
    int j = (c->size - i) & mask;
    float angle = 6.2831853f * clouds_chance(&c->seed);
    float other = angle + 6.2831853f * c->wide * (clouds_chance(&c->seed) - 0.5f);
    float lr, li, rr, ri;
    if (c->is_made) {
      float level = c->level[i] * 0.5f * (float)c->size;
      lr = level; li = 0.0f; rr = level; ri = 0.0f;
    }
    else {                                              /* two sounds in one fft */
      lr = 0.5f * (c->re[i] + c->re[j]); li = 0.5f * (c->im[i] - c->im[j]);
      rr = 0.5f * (c->im[i] + c->im[j]); ri = 0.5f * (c->re[j] - c->re[i]);
    }
    if ((i == 0) || (i == j)) lr = li = rr = ri = 0.0f;
    float x = cosf(angle), y = sinf(angle), z = cosf(other), w = sinf(other);
    float a_re = lr * x - li * y, a_im = lr * y + li * x;
    float b_re = rr * z - ri * w, b_im = rr * w + ri * z;
    c->re[i] = a_re - b_im; c->im[i] = a_im + b_re;
    c->re[j] = a_re + b_im; c->im[j] = b_re - a_im;
  }
}

static inline int clouds_work(clouds* c) {
  enum { fills = 16, turns = 16 };
  int bits = 0, step = c->step++;
  while ((1 << bits) < c->size) bits++;
  if (step < fills) {
    int all = c->is_made ? c->size / 2 + 1 : c->size;
    c->from = (int)((int64_t)all * step / fills);
    c->until = (int)((int64_t)all * (step + 1) / fills);
    if (c->is_made) for (int i=c->from; i<c->until; i++) c->level[i] = 0.0f;
    return clouds_fill;
  }
  step -= fills;
  if (!c->is_made) {
    if (step == 0) {
      float scale = 1.6329932f;                         /* the window takes away some of it */
      for (int i=0; i<c->size; i++) { float w = fft_window(i,c->size) * scale; c->re[i] *= w; c->im[i] *= w; }
      return clouds_nothing;
    }
    if (step == 1) { fft_order(c->re,c->im,c->size); return clouds_nothing; }
    step -= 2;
    if (step < bits) { fft_step(c->re,c->im,c->size,2 << step); return clouds_nothing; }
    step -= bits;
  }
  if (step < turns) { clouds_turn(c,c->size / 2 * step / turns,c->size / 2 * (step + 1) / turns); return clouds_nothing; }
  step -= turns;
  if (step == 0) { c->re[c->size / 2] = c->im[c->size / 2] = 0.0f; fft_order(c->im,c->re,c->size); return clouds_nothing; }
  if (step <= bits) { fft_step(c->im,c->re,c->size,1 << step); return clouds_nothing; }
  c->step = -1;                                         /* ready */
  return clouds_nothing;
}

static inline int clouds_next(clouds* c, float seconds, float sr) {
  c->rest_left *= 0.99f;
  c->rest_right *= 0.99f;
  if (!c->size || ((c->step < 0) && (!c->is_heard || (++c->at >= c->heard_size / 2)))) {
    if (c->step < 0) {                                  /* the next one is heard, while the one before fades away */
      float scale = 1.0f / (float)c->size;
      int half = c->heard_size / 2;
      if (c->is_heard) for (int i=0; i<half; i++) { c->old_left[i] = c->left[i + half]; c->old_right[i] = c->right[i + half]; }
      for (int i=0; i<c->size; i++) { c->left[i] = c->re[i] * scale; c->right[i] = c->im[i] * scale; }
      c->old_size = c->is_heard ? c->heard_size : 0;
      c->heard_size = c->size;
      c->is_heard = 1;
      c->at = 0;
    }
    int size = 1024;
    int most = c->is_heard ? c->heard_size * 2 : 4096;    /* the first ones are shorter, so a note begins at once and isn't a lot of work */
    if (most > clouds_most) most = clouds_most;
    while (((float)size * 1.5f < seconds * sr) && (size < most)) size *= 2;
    c->size = size;
    c->step = 0;
    c->wait = 0;
    return clouds_begin;
  }
  if (c->step >= 0) {
    int heard = c->is_heard ? c->heard_size / 2 : c->size / 2;
    int each = heard / 75;                              /* there are fewer than 70 steps */
    if (c->is_heard) c->at++;
    else if (each > 16) each = 16;
    if (each < 1) each = 1;
    if (++c->wait >= each) { c->wait = 0; return clouds_work(c); }
  }
  return clouds_nothing;
}
