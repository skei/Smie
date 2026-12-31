// partials: sound as a list of sines, each with a frequency and a loudness, on a wire. partials makes the list, partials_sound plays it, and the
// modules between them change it. nothing is late, there is one list for each note, and never any aliasing. up to 512 sines
//
// wire: partials partials_list color b99cf2
//
//   the wire is 0 most of the time, and a partials_list in the sample where there is a new one. that is every 64th sample at 44100 and 48000 Hz:
//
//     in->count         how many there are
//     in->hz[i]         where each of them is. in any order
//     in->level[i]      how loud. 1 is a sine from -1 to 1. below 0 is upside down
//     in->freq          the tone they belong to, for things that should follow the keys
//     in->frames        how many samples until the next list: 8, 16, 32 and so on. partials_sound glides there, so nothing clicks
//
//   what comes in belongs to another module, so make your own:
//
//     state:   partials_own made; partials_look look;
//     sample:  if (in) {
//                partials_copy(&s.made,in);
//                for (int i=0; i<in->count; i++) s.made.level[i] *= 0.5f;          and s.made.hz[i], s.made.list.count and s.made.list.freq
//                out = partials_send(&s.made,&s.look);                             leave out the look (0) if there is no picture
//              }
//     gfx:     partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);                         low to high, 20 to 20000 Hz. (needs the unit gfx too)
//
//   to begin a list:  if (partials_due(&s.wait,sr)) ...  is 1 when it is time for a new one. s.wait is an int. frames is partials_frames(sr)
//   quick math, for all 512 of them each time:  partials_log2(x), partials_exp2(x), partials_db(x) (dB to how loud), partials_random(&s.seed) (0 to 1),
//   and partials_chance(number), that is always the same for the same number
//   to play them:  see partials_sound.mod, and partials_play further down

enum { partials_most = 512, partials_frames_most = 256 };

typedef struct {
  const float* hz;
  const float* level;
  int   count, frames;
  float freq;
} partials_list;

typedef struct {
  partials_list list;
  float hz[partials_most], level[partials_most];
} partials_own;

typedef struct { float hz[partials_most], level[partials_most]; int count; } partials_look;

//---------- math. good to about 0.0001, and much quicker than the ordinary ones

static inline float partials_log2(float x) {
  union { float f; int32_t i; } u;
  u.f = (x > 1e-30f) ? x : 1e-30f;
  const int32_t e = ((u.i - 0x3f3504f3) >> 23);              // so the rest is between 0.707 and 1.414
  u.i -= (int32_t)((uint32_t)e << 23);
  const float a = (u.f - 1.0f) / (u.f + 1.0f), b = a * a;
  return (float)e + a * (2.8853900f + b * (0.96179670f + b * (0.57707802f + b * 0.41219859f)));
}

static inline float partials_exp2(float x) {
  x = (x < -100.0f) ? -100.0f : (x > 100.0f) ? 100.0f : x;
  const int whole = (int)(x + 200.5f) - 200;
  const float a = x - (float)whole;                          // -0.5 to 0.5
  union { int32_t i; float f; } u;
  u.i = (whole + 127) << 23;
  return u.f * (1.0f + a * (0.69314718f + a * (0.24022651f + a * (0.05550411f + a * (0.00961813f + a * 0.00133336f)))));
}

static inline float partials_db(float x) { return partials_exp2(x * 0.16609640f); }
static inline float partials_limit(float x) { return !(x > 0.0f) ? 0.0f : (x < 1.0f) ? x : 1.0f; }

static inline float partials_random(uint32_t* seed) {
  *seed = *seed * 1664525u + 1013904223u;
  return (float)(*seed >> 8) / 16777216.0f;
}

// the same number gives the same answer, and the next one something else. 0 to 1

static inline float partials_chance(uint32_t x) {
  x = (x ^ (x >> 16)) * 0x45d9f3bu;
  x = (x ^ (x >> 16)) * 0x45d9f3bu;
  return (float)((x ^ (x >> 16)) >> 8) / 16777216.0f;
}

//---------- lists

static inline int partials_frames(float sr) {
  int frames = 8;
  while ((frames < partials_frames_most) && ((float)(frames * 2) <= sr / 600.0f)) frames *= 2;
  return frames;
}

static inline int partials_due(int* wait, float sr) {
  if (*wait > 0) { --*wait; return 0; }
  *wait = partials_frames(sr) - 1;
  return 1;
}

static inline void partials_copy(partials_own* own, const partials_list* in) {
  own->list = *in;
  memcpy(own->hz,in->hz,sizeof(float) * (size_t)in->count);
  memcpy(own->level,in->level,sizeof(float) * (size_t)in->count);
}

static inline const partials_list* partials_send(partials_own* own, partials_look* look) {
  own->list.hz = own->hz;
  own->list.level = own->level;
  if (look) {
    look->count = own->list.count;
    memcpy(look->hz,own->hz,sizeof(float) * (size_t)own->list.count);
    memcpy(look->level,own->level,sizeof(float) * (size_t)own->list.count);
  }
  return &own->list;
}

//---------- playing: a sine for each, four at a time, and two of those at the same time, so the processor never waits
//
//   state:   partials_bank bank;
//   init:    partials_start(&s.bank,together);        1: all of them begin at 0. 0: they are spread, so there is no peak where they meet
//   sample:  partials_play(&s.bank,in,wide,sr,&left,&right);         in is the wire. wide: 0 to 1, how far to the sides they are

#if defined(__GNUC__) && !defined(__TINYC__)
  enum { partials_lanes = 4 };
  typedef float partials_wide __attribute__((vector_size(16),aligned(4),may_alias));
  #define partials_sum(x) ((x)[0] + (x)[1] + (x)[2] + (x)[3])
#else
  enum { partials_lanes = 1 };
  typedef float partials_wide;
  #define partials_sum(x) (x)
#endif

#define partials_at(list,i) (*(partials_wide*)((list) + (i)))

typedef struct {
  float c[partials_most], d[partials_most];                  // the cosine and sine of where each of them is
  float left[partials_most], right[partials_most];           // how loud they are now
  float side[partials_most];                                 // where each belongs, -1 to 1
  float out_left[partials_frames_most], out_right[partials_frames_most];
  int   count, frames, pos;                                  // how many that sound, and what is ready to be played
} partials_bank;

static inline void partials_start(partials_bank* b, int together) {
  uint32_t seed = 12345u;
  for (int i=0; i<partials_most; i++) {
    const float a = together ? 0.0f : 6.2831853f * partials_random(&seed);
    b->c[i] = cosf(a);
    b->d[i] = sinf(a);
    b->side[i] = (i == 0) ? 0.0f : ((i & 1) ? 1.0f : -1.0f) * (0.4f + 0.6f * partials_random(&seed));
  }
}

static inline void partials_make(partials_bank* b, const partials_list* in, float wide, float sr) {
  float turn[partials_most], left[partials_most], right[partials_most];
  const int count = in ? in->count : 0, frames = in ? in->frames : b->frames, all = (count > b->count) ? count : b->count;
  if (frames < 1) return;
  const float most = 0.47f * sr, half = 3.14159265f / sr;
  for (int i=0; i<count; i++) {
    float hz = in->hz[i];
    const float room = (most - hz) / (0.03f * sr);           // the ones that are too high fade away
    float level = in->level[i];
    if (!(hz >= 0.0f) || !(room > 0.0f)) { hz = 0.0f; level = 0.0f; }
    else if (room < 1.0f) level *= room;
    if (!(fabsf(level) < 100.0f)) level = 0.0f;
    const float side = b->side[i] * wide;
    turn[i] = hz * half;
    left[i] = level * (1.0f - side) / (1.0f + 0.4f * side * side);           // as loud together, wherever it is
    right[i] = level * (1.0f + side) / (1.0f + 0.4f * side * side);
  }
  for (int i=count; i<((all + 7) & ~7); i++) turn[i] = left[i] = right[i] = 0.0f;

  partials_wide sum_left[partials_frames_most], sum_right[partials_frames_most];
  memset(sum_left,0,sizeof(partials_wide) * (size_t)frames);
  memset(sum_right,0,sizeof(partials_wide) * (size_t)frames);
  const float each = 1.0f / (float)frames;
  enum { one = partials_lanes, two = partials_lanes * 2 };
  for (int i=0; i<all; i+=two) {
    float heard = 0.0f;
    for (int j=i; j<i+two; j++) heard += fabsf(left[j]) + fabsf(right[j]) + fabsf(b->left[j]) + fabsf(b->right[j]);
    if (heard < 1e-6f) {
      for (int j=i; j<i+two; j++) b->left[j] = b->right[j] = 0.0f;
      continue;
    }

    // where they are, and how far they turn in one sample

    partials_wide y[2], v[2], much[2];
    for (int j=0; j<2; j++) {
      const int at = i + j * one;
      const partials_wide a = partials_at(turn,at), aa = a * a;                                                // half of the angle
      const partials_wide sine = a * (1.0f + aa * (-1.6666667e-1f + aa * (8.3333333e-3f + aa * (-1.9841270e-4f + aa * (2.7557319e-6f + aa * -2.5052108e-8f)))));
      const partials_wide cosine = 1.0f + aa * (-0.5f + aa * (4.1666667e-2f + aa * (-1.3888889e-3f + aa * (2.4801587e-5f + aa * (-2.7557319e-7f + aa * 2.0876757e-9f)))));
      const partials_wide less = 2.0f * sine * sine;                                                           // 1 minus the cosine. exact for the low ones too
      partials_wide step_c = 1.0f - less, step_d = 2.0f * sine * cosine;
      partials_wide c = partials_at(b->c,at), d = partials_at(b->d,at);
      const partials_wide size = 1.5f - 0.5f * (c * c + d * d);                                                // it stays on the circle
      c *= size;
      d *= size;
      y[j] = d;
      v[j] = d * less + c * step_d;                                                                            // how far it moved in the sample before
      much[j] = 2.0f * less;
      for (int n=1; n<frames; n*=2) {                                                                          // where it is after all of them: twice as far each time
        const partials_wide x = 2.0f * step_c * step_d;
        step_c = step_c * step_c - step_d * step_d;
        step_d = x;
      }
      partials_at(b->c,at) = c * step_c - d * step_d;
      partials_at(b->d,at) = d * step_c + c * step_d;
    }

    // a sine is something that is pulled back to the middle, as much as it is away from it

    partials_wide y0 = y[0], y1 = y[1], v0 = v[0], v1 = v[1];
    const partials_wide much0 = much[0], much1 = much[1];
    partials_wide l0 = partials_at(b->left,i), l1 = partials_at(b->left,i + one), r0 = partials_at(b->right,i), r1 = partials_at(b->right,i + one);
    const partials_wide more_l0 = (partials_at(left,i) - l0) * each, more_l1 = (partials_at(left,i + one) - l1) * each;
    const partials_wide more_r0 = (partials_at(right,i) - r0) * each, more_r1 = (partials_at(right,i + one) - r1) * each;
    for (int k=0; k<frames; k++) {
      sum_left[k] += l0 * y0 + l1 * y1;
      sum_right[k] += r0 * y0 + r1 * y1;
      v0 -= much0 * y0;
      v1 -= much1 * y1;
      y0 += v0;
      y1 += v1;
      l0 += more_l0;
      l1 += more_l1;
      r0 += more_r0;
      r1 += more_r1;
    }
    for (int j=i; j<i+two; j++) { b->left[j] = left[j]; b->right[j] = right[j]; }
  }
  for (int k=0; k<frames; k++) {
    b->out_left[k] = partials_sum(sum_left[k]);
    b->out_right[k] = partials_sum(sum_right[k]);
  }
  b->count = count;
  b->frames = frames;
  b->pos = 0;
}

static inline void partials_play(partials_bank* b, const partials_list* in, float wide, float sr, float* left, float* right) {
  if (in) partials_make(b,in,wide,sr);
  else if ((b->pos >= b->frames) && (b->count > 0)) partials_make(b,0,wide,sr);        // nothing comes any more, so they fade away
  *left = *right = 0.0f;
  if (b->pos < b->frames) {
    *left = b->out_left[b->pos];
    *right = b->out_right[b->pos];
    b->pos++;
  }
}

//---------- showing: a line for each of them, 72 dB high

#define partials_show(gfx,look,x,y,w,h) do { \
    const partials_look* p_l = (look); \
    const float p_x = (x), p_y = (y), p_w = (w), p_h = (h); \
    float p_high[256]; \
    const int p_columns = (p_w < 510.0f) ? (int)(p_w * 0.5f) + 1 : 256; \
    for (int p_i=0; p_i<p_columns; p_i++) p_high[p_i] = 0.0f; \
    for (int p_i=0; (p_i<p_l->count) && (p_i<partials_most); p_i++) { \
      const float p_at = partials_log2(p_l->hz[p_i] * 0.05f) / 9.9657843f; \
      const float p_up = 1.0f + 6.0205999f * partials_log2(fabsf(p_l->level[p_i])) / 72.0f; \
      const int p_column = (int)(p_at * (float)p_columns); \
      if ((p_at >= 0.0f) && (p_at < 1.0f) && (p_up > p_high[p_column])) p_high[p_column] = (p_up < 1.0f) ? p_up : 1.0f; \
    } \
    gfx_theme(gfx_back,1.0f); \
    gfx_rect(p_x,p_y,p_w,p_h); \
    for (int p_i=0; p_i<p_columns; p_i++) if (p_high[p_i] > 0.01f) { \
      gfx_theme(gfx_accent,0.35f + 0.65f * p_high[p_i]); \
      gfx_rect(p_x + p_w * (float)p_i / (float)p_columns,p_y + p_h * (1.0f - p_high[p_i]),fmaxf(p_w / (float)p_columns - 0.6f,1.0f),p_h * p_high[p_i]); \
    } \
  } while (0)
