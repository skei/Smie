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
   s.c.volume is multiplied with all of the levels. it is 1, and can be changed until the last time you fill
   (when s.c.until is s.c.size / 2 + 1).

   s.c.wide: 0 = the sides are turned together, 1 = each by itself.
   the work is a lot, so it is divided in hundreds of small pieces, spread evenly over the time there is. nothing here may do much in
   one sample: many voices can begin at the same time, and then all of them do it in the same block */

enum { clouds_most = 32768, clouds_nothing = 0, clouds_begin = 1, clouds_fill = 2 };

typedef struct {
  int size, heard_size, old_size;
  int from, until;
  int step;             /* of the work */
  int wait;             /* samples since the work began */
  int at;               /* in the one that is heard */
  int is_heard, is_made;
  int now;              /* which of the three sounds is heard. the next one is made, and the one after that is the old one */
  float volume;
  float wide;
  float rest_left, rest_right;      /* what was heard when it was started again. fades quickly, so it doesn't click */
  uint32_t seed;
  float *re, *im;                   /* the one that is being made. they are only right after clouds_next */
  float level[clouds_most / 2 + 1];                     /* from here it isn't cleared when it starts, because that takes time */
  float sound_left[3][clouds_most], sound_right[3][clouds_most];
} clouds;

static inline float clouds_chance(uint32_t* seed) {     /* 0 to 1 */
  *seed = *seed * 1664525u + 1013904223u;
  return (float)(*seed >> 8) / 16777216.0f;
}

static inline float clouds_mix(const clouds* c, const float (*sound)[clouds_most]) {
  if (!c->is_heard) return 0.0f;
  int fade = ((c->old_size > 0) && (c->old_size < c->heard_size)) ? c->old_size / 2 : c->heard_size / 2;      /* the shortest of them */
  float out = sound[c->now][c->at & (clouds_most - 1)] / (float)c->heard_size;
  if (c->at >= fade) return out;
  float x = 1.5707963f * (float)c->at / (float)fade;
  return out * sinf(x) + (c->old_size ? sound[(c->now + 2) % 3][c->at + c->old_size / 2] / (float)c->old_size * cosf(x) : 0.0f);
}

static inline float clouds_left(const clouds* c) { return clouds_mix(c,(const float (*)[clouds_most])c->sound_left) + c->rest_left; }
static inline float clouds_right(const clouds* c) { return clouds_mix(c,(const float (*)[clouds_most])c->sound_right) + c->rest_right; }

static inline void clouds_start(clouds* c) {
  float left = clouds_left(c), right = clouds_right(c);
  int made = c->is_made;
  uint32_t seed = c->seed;
  memset(c,0,(size_t)((char*)c->level - (char*)c));
  c->is_made = made;
  c->seed = seed + 1u;
  c->wide = 1.0f;
  c->volume = 1.0f;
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
      float level = c->level[i] * c->volume * 0.5f * (float)c->size;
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

/* how many pieces each part of the work is in. they take about as long, each of them */

static inline int clouds_fills(const clouds* c) { return (c->size > 2048) ? c->size / 128 : 16; }
static inline int clouds_turns(const clouds* c) { return (c->size > 2048) ? c->size / 256 : 8; }
static inline int clouds_parts(const clouds* c) { return (c->size > 2048) ? c->size / 2048 : 1; }

static inline int clouds_bits(const clouds* c) {
  int bits = 0;
  while ((1 << bits) < c->size) bits++;
  return bits;
}

static inline int clouds_steps(const clouds* c) {
  int bits = clouds_bits(c), parts = clouds_parts(c);
  int steps = clouds_fills(c) + clouds_turns(c) + (4 + bits) * parts;         /* fill, turn, order and fft */
  return c->is_made ? steps : steps + (8 + bits) * parts;       /* and window, order and fft */
}

static inline int clouds_work(clouds* c) {
  int bits = clouds_bits(c), parts = clouds_parts(c), fills = clouds_fills(c), turns = clouds_turns(c), size = c->size, step = c->step++;
  if (c->step >= clouds_steps(c)) c->step = -1;         /* this is the last one, and then it is ready */
  if (step < fills) {
    int all = c->is_made ? size / 2 + 1 : size;
    c->from = (int)((int64_t)all * step / fills);
    c->until = (int)((int64_t)all * (step + 1) / fills);
    if (c->is_made) for (int i=c->from; i<c->until; i++) c->level[i] = 0.0f;
    return clouds_fill;
  }
  step -= fills;
  if (!c->is_made) {
    if (step < parts * 4) {
      float scale = 1.6329932f;                         /* the window takes away some of it */
      for (int i=size/4/parts*step; i<size/4/parts*(step+1); i++) { float w = fft_window(i,size) * scale; c->re[i] *= w; c->im[i] *= w; }
      return clouds_nothing;
    }
    step -= parts * 4;
    if (step < parts * 4) { fft_order_some(c->re,c->im,size,step,parts * 4); return clouds_nothing; }
    step -= parts * 4;
    if (step < bits * parts) { fft_step_some(c->re,c->im,size,2 << (step / parts),step % parts,parts); return clouds_nothing; }
    step -= bits * parts;
  }
  if (step < turns) { clouds_turn(c,size / 2 / turns * step,size / 2 / turns * (step + 1)); return clouds_nothing; }
  step -= turns;
  if (step == 0) c->re[size / 2] = c->im[size / 2] = 0.0f;
  if (step < parts * 4) { fft_order_some(c->im,c->re,size,step,parts * 4); return clouds_nothing; }
  step -= parts * 4;
  fft_step_some(c->im,c->re,size,2 << (step / parts),step % parts,parts);
  return clouds_nothing;
}

static inline int clouds_next(clouds* c, float seconds, float sr) {
  int what = clouds_nothing;
  c->rest_left *= 0.99f;
  c->rest_right *= 0.99f;
  if (!c->size || ((c->step < 0) && (!c->is_heard || (++c->at >= c->heard_size / 2)))) {
    if (c->step < 0) {                                  /* the next one is heard, while the one before fades away */
      c->old_size = c->is_heard ? c->heard_size : 0;
      c->heard_size = c->size;
      c->now = (c->now + 1) % 3;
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
    what = clouds_begin;
  }
  else if (c->step >= 0) {
    int time = c->heard_size / 2 / 10 * 9;              /* it is ready a little before it is needed */
    if (c->is_heard) c->at++;
    else {                                              /* but the first one is needed at once */
      int each = c->size / 150;
      time = ((each > 16) ? 16 : each) * (c->is_made ? 34 + clouds_bits(c) : 36 + 2 * clouds_bits(c));
    }
    c->wait++;
    if ((int64_t)c->wait * clouds_steps(c) >= (int64_t)(c->step + 1) * time) what = clouds_work(c);
  }
  int next = (c->now + 1) % 3;                          /* each time, because the whole of it can be moved to another place */
  c->re = c->sound_left[next];
  c->im = c->sound_right[next];
  return what;
}
