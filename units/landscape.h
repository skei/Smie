// landscape: a point that runs around in a landscape, once for each wave. how high the ground is there, is the sound.
// write "uses landscape" in a module. landscape_draw, to show it in a picture, is in the unit landscape_look
//
//   a landscape is a table with float land[landscape_all]: 256 x 256 heights, and after them smaller and softer ones for high notes
//     prepare:  put something in the first 256 x 256, line by line, and then landscape_soften(land)
//     sample:   landscape_read(land,level,x,y)          x and y are 0 to 1, and then the same one begins again. level 0 has all details, 1 half of them...
//
//   landscape_orbit(phase,loops,narrow,c,d,&x,&y)     where the point is in the loop. c and d are the cosine and sine of how far it is turned
//   landscape_place(&s.path,phase,loops,narrow,c,d,&x,&y)     the same, but along a path that comes in on a wire, if there is one:
//     state:    landscape_path path;
//     block:    landscape_path_move(&s.path,narrow)     so a point that is dragged doesn't click
//     sample:   if (values_is_new(path,&s.path.seen)) landscape_path_new(&s.path,path ? path->now : 0,path ? path->rows : 0,path ? path->size : 0);
//               landscape_around(&s.path,loops,narrow)  how long the way around is, compared to a circle
//   landscape_radius(size,much)                       how large the loop is, less for high notes. much is how fast it would run, in points for each sample
//   landscape_level(speed)                            the level that fits, when it runs so many points
//   landscape_sin(x)                                  a fast sine, where 1 is all the way around, for landscapes that are calculated while they play

enum { landscape_size = 256, landscape_levels = 6, landscape_all = 256 * 256 + 128 * 128 + 64 * 64 + 32 * 32 + 16 * 16 + 8 * 8 };

static inline void landscape_soften(float* land) {
  static const float much[7] = { 0.015625f, 0.09375f, 0.234375f, 0.3125f, 0.234375f, 0.09375f, 0.015625f };
  float sum = 0.0f, most = 1e-6f;                            // from -1 to 1, and 0 in the middle
  for (int i=0; i<landscape_size*landscape_size; i++) sum += land[i];
  sum /= (float)(landscape_size * landscape_size);
  for (int i=0; i<landscape_size*landscape_size; i++) { land[i] -= sum; most = fmaxf(most,fabsf(land[i])); }
  for (int i=0; i<landscape_size*landscape_size; i++) land[i] /= most;
  for (int size=landscape_size; size>8; size/=2) {
    float* to = land + size * size;
    for (int y=0; y<size/2; y++) for (int x=0; x<size/2; x++) {
      float value = 0.0f;
      for (int b=0; b<7; b++) for (int a=0; a<7; a++) value += much[a] * much[b] * land[((y * 2 + b - 3) & (size - 1)) * size + ((x * 2 + a - 3) & (size - 1))];
      to[y * (size / 2) + x] = value;
    }
    land = to;
  }
}

static inline float landscape_part(float x) { const float part = x - (float)(int)x; return (part < 0.0f) ? part + 1.0f : part; }     // what is after the comma. floorf is slow on old processors

// a smooth curve through 4 x 4 points

static inline float landscape_smooth(const float* land, int size, float x, float y) {
  const float px = landscape_part(x) * (float)size, py = landscape_part(y) * (float)size;
  const int ix = (int)px, iy = (int)py, mask = size - 1;
  const int x0 = (ix - 1) & mask, x1 = ix & mask, x2 = (ix + 1) & mask, x3 = (ix + 2) & mask;
  const float a = px - (float)ix, b = py - (float)iy;
  const float a0 = a * (-0.5f + a * (1.0f - 0.5f * a)), a1 = 1.0f + a * a * (1.5f * a - 2.5f), a2 = a * (0.5f + a * (2.0f - 1.5f * a)), a3 = a * a * (0.5f * a - 0.5f);
  const float bx[4] = { b * (-0.5f + b * (1.0f - 0.5f * b)), 1.0f + b * b * (1.5f * b - 2.5f), b * (0.5f + b * (2.0f - 1.5f * b)), b * b * (0.5f * b - 0.5f) };
  float sum = 0.0f;
  for (int i=0; i<4; i++) {
    const float* row = land + ((iy + i - 1) & mask) * size;
    sum += bx[i] * (a0 * row[x0] + a1 * row[x1] + a2 * row[x2] + a3 * row[x3]);
  }
  return sum;
}

static inline float landscape_read(const float* land, float level, float x, float y) {
  const int whole = (level < (float)(landscape_levels - 1)) ? (int)level : landscape_levels - 2;
  const float part = level - (float)whole;
  float sum = 0.0f;
  for (int i=0; i<whole; i++) land += (landscape_size >> i) * (landscape_size >> i);
  if (part < 1.0f) sum += (1.0f - part) * landscape_smooth(land,landscape_size >> whole,x,y);
  if (part > 0.0f) sum += part * landscape_smooth(land + (landscape_size >> whole) * (landscape_size >> whole),landscape_size >> (whole + 1),x,y);
  return sum;
}

static inline void landscape_orbit(float phase, float loops, float narrow, float c, float d, float* x, float* y) {
  const float a = 6.2831853f * phase, px = cosf(a), py = (1.0f - narrow) * sinf(a * loops);
  *x = px * c - py * d;
  *y = px * d + py * c;
}

// a path instead of the loop: 129 places from -1 to 1, first all the x and then all the y, and the last is the first again

typedef struct { float now[2 * 129], want[2 * 129], length; int seen, on; } landscape_path;

static inline void landscape_path_new(landscape_path* p, const float* from, int rows, int size) {      // from is 0 to 1, a row with x and a row with y
  const int was_on = p->on;
  p->on = from && (rows > 1) && (size > 0);
  if (!p->on) return;
  for (int row=0; row<2; row++) {
    float* to = p->want + 129 * row;
    for (int i=0; i<128; i++) {                              // the same number of places, however many there are in what comes in
      const float place = (float)i / 128.0f * (float)size;
      const int j = (int)place, k = (j + 1 < size) ? j + 1 : 0;
      const float* list = from + row * size;
      const float value = fminf(fmaxf(list[j] + (list[k] - list[j]) * (place - (float)j),0.0f),1.0f);
      to[i] = row ? 1.0f - 2.0f * value : 2.0f * value - 1.0f;      // up in the path is to the back in the picture
    }
    to[128] = to[0];
  }
  if (!was_on) memcpy(p->now,p->want,sizeof(p->now));
}

static inline void landscape_path_move(landscape_path* p, float narrow) {
  float sum = 0.0f;
  if (!p->on) return;
  for (int i=0; i<2*129; i++) p->now[i] += (p->want[i] - p->now[i]) * 0.1f;
  for (int i=0; i<128; i++) {
    const float dx = p->now[i + 1] - p->now[i], dy = (1.0f - narrow) * (p->now[130 + i] - p->now[129 + i]);
    sum += dx * dx + dy * dy;
  }
  p->length = sqrtf(128.0f * sum) / 6.2831853f;                           // a long step counts more
}

static inline float landscape_around(const landscape_path* p, float loops, float narrow) {
  return p->on ? p->length : sqrtf(1.0f + loops * loops * (1.0f - narrow) * (1.0f - narrow));
}

static inline void landscape_place(const landscape_path* p, float phase, float loops, float narrow, float c, float d, float* x, float* y) {
  if (!p || !p->on) { landscape_orbit(phase,loops,narrow,c,d,x,y); return; }
  const float at = phase * 128.0f;
  const int i = (at < 127.0f) ? (int)at : 127;
  const float part = at - (float)i;
  const float px = p->now[i] + (p->now[i + 1] - p->now[i]) * part, py = (1.0f - narrow) * (p->now[129 + i] + (p->now[130 + i] - p->now[129 + i]) * part);
  *x = px * c - py * d;
  *y = px * d + py * c;
}

static inline float landscape_radius(float size, float much) {
  const float radius = 0.5f * size * size, x = radius * much * 0.1f;
  return radius / sqrtf(1.0f + x * x);
}

static inline float landscape_level(float speed) { return fminf(fmaxf(log2f(speed * 1.2f + 1e-9f),0.0f),(float)(landscape_levels - 1)); }

static inline float landscape_sin(float x) {
  x -= (float)(int)x;
  if (x < 0.0f) x += 1.0f;
  x = (x < 0.5f) ? x : x - 1.0f;                              // -0.5 to 0.5
  const float y = 8.0f * x - 16.0f * x * fabsf(x);
  return 0.225f * (y * fabsf(y) - y) + y;
}

//---------- the sound of it: what is the same all the time is taken away, and it is about as loud everywhere

typedef struct { float last, slow, gain, want; int started; } landscape_sound;

static inline void landscape_loud(landscape_sound* s, const float* heights, int count) {        // once in a while, with some heights along the loop
  float sum = 0.0f, all = 0.0f;
  for (int i=0; i<count; i++) { sum += heights[i]; all += heights[i] * heights[i]; }
  sum /= (float)count;
  s->want = 0.22f / (sqrtf(fmaxf(all / (float)count - sum * sum,0.0f)) + 0.02f);
  if (!s->started) s->gain = s->want;
}

static inline float landscape_out(landscape_sound* s, float height, float fall, float follow) {
  if (!s->started) { s->last = height; s->started = 1; }
  s->slow = height - s->last + fall * s->slow;
  s->last = height;
  const float out = s->slow * s->gain;
  s->gain += follow * (s->want - s->gain);
  return out;
}
