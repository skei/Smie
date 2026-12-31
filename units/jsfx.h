// jsfx: what a script from Reaper has, and C has not. for modules that are made by tools/jsfx_to_mod.py
//
//   numbers:   jsfx_same(a,b)                      as ==, but very small differences don't matter
//              jsfx_and, jsfx_or, jsfx_xor, jsfx_mod, jsfx_left, jsfx_right      with whole numbers. x mod 0 is 0
//              jsfx_rand(&s.seed,most)             0 to most
//   memory:    list[jsfx_at(i,size)]               the place in the memory. all places outside of it are the last one, which isn't used
//              jsfx_set(list,size,to,value,count), jsfx_copy(list,size,to,from,count)
//   midi in:   jsfx_keys keys;                     in state:. in block: jsfx_listen(&s.keys,last_note_number,last_note_held,last_note_keys,last_note_velocities);
//              while (jsfx_receive(&s.keys,&offset,&msg1,&msg23)) { ... }
//   midi out:  jsfx_sent sent;                     which of the 16 notes of a module is used for which key
//   gfx:       jsfx_screen screen;                 points that stay from one time to the next, as in a script. it is shown with jsfx_show
//
// the scripts change their variables while they draw, and a module can't. so gfx: goes around that, with a pointer that isn't const.
// nothing breaks, but the sound and the picture can change the same variable at the same time, just as in Reaper

//---------- numbers

static inline int    jsfx_same(double a, double b)  { return fabs(a - b) < 0.00001; }
static inline int64_t jsfx_whole(double x)          { return ((x > -9e18) && (x < 9e18)) ? (int64_t)x : 0; }
static inline double jsfx_and(double a, double b)   { return (double)(jsfx_whole(a) & jsfx_whole(b)); }
static inline double jsfx_or(double a, double b)    { return (double)(jsfx_whole(a) | jsfx_whole(b)); }
static inline double jsfx_xor(double a, double b)   { return (double)(jsfx_whole(a) ^ jsfx_whole(b)); }
static inline double jsfx_left(double a, double b)  { return (double)(int32_t)((uint32_t)jsfx_whole(a) << (jsfx_whole(b) & 31)); }
static inline double jsfx_right(double a, double b) { return (double)((int32_t)jsfx_whole(a) >> (jsfx_whole(b) & 31)); }
static inline double jsfx_sign(double x)            { return (x > 0.0) ? 1.0 : (x < 0.0) ? -1.0 : 0.0; }
static inline double jsfx_sqr(double x)             { return x * x; }

static inline double jsfx_mod(double a, double b) {
  const int64_t x = jsfx_whole(fabs(a)), y = jsfx_whole(fabs(b));
  return y ? (double)(x % y) : 0.0;
}

static inline double jsfx_rand(uint32_t* seed, double most) {
  *seed = *seed * 1664525u + 1013904223u;
  return (double)(*seed >> 4) / 268435456.0 * ((most < 1.0) ? 1.0 : floor(most));
}

//---------- memory

static inline int jsfx_at(double i, int size) { return ((i > -0.00001) && (i < (double)size - 1.0)) ? (int)(i + 0.00001) : size - 1; }

static inline void jsfx_set(double* list, int size, double to, double value, double count) {
  const int at = jsfx_at(to,size), most = size - 1 - at, many = (count > 0.0) ? (count < (double)most) ? (int)count : most : 0;
  for (int i=0; i<many; i++) list[at + i] = value;
}

static inline void jsfx_copy(double* list, int size, double to, double from, double count) {
  const int a = jsfx_at(to,size), b = jsfx_at(from,size), most = size - 1 - ((a > b) ? a : b);
  const int many = (count > 0.0) ? (count < (double)most) ? (int)count : most : 0;
  memmove(list + a,list + b,(size_t)many * sizeof(double));
}

//---------- midi in. what has happened with the keys since last time, as messages. msg23 is the second byte + 256 * the third

enum { jsfx_most_messages = 64 };

typedef struct {
  int number, held;
  int keys[16];
  float velocities[16];
  int count, at;
  int list[jsfx_most_messages][3];
  int controls[128];                      // what they were, + 1. 0: nobody has said
} jsfx_keys;

static inline void jsfx_message(jsfx_keys* k, int status, int data1, int data2) {
  if (k->count >= jsfx_most_messages) return;
  k->list[k->count][0] = status;
  k->list[k->count][1] = data1;
  k->list[k->count++][2] = data2;
}

static inline void jsfx_listen(jsfx_keys* k, int number, int held, const int* keys, const float* velocities) {
  k->count = k->at = 0;
  const int hits = number - k->number, fresh = (hits < 0) ? 0 : (hits < held) ? hits : held;       // so many of the last ones are new
  for (int i=0; i<k->held; i++) {
    int is_there = 0;
    for (int j=0; j<held-fresh; j++) if (keys[j] == k->keys[i]) is_there = 1;
    if (!is_there) jsfx_message(k,0x80,k->keys[i],64);
  }
  for (int j=held-fresh; j<held; j++) {
    const int hard = (int)(velocities[j] * 127.0f + 0.5f);
    jsfx_message(k,0x90,keys[j],(hard < 1) ? 1 : (hard > 127) ? 127 : hard);
  }
  for (int i=0; i<held; i++) k->keys[i] = keys[i];
  k->held = held;
  k->number = number;
}

static inline void jsfx_listen_controls(jsfx_keys* k, const float* controls) {
  for (int i=0; i<128; i++) {
    const int now = (controls[i] < 0.0f) ? 0 : 1 + (int)(controls[i] * 127.0f + 0.5f);
    if (now && (now != k->controls[i])) jsfx_message(k,0xb0,i,now - 1);
    k->controls[i] = now;
  }
}

static inline int jsfx_receive3(jsfx_keys* k, double* offset, double* msg1, double* msg2, double* msg3) {
  if (k->at >= k->count) return 0;
  *offset = 0.0;
  *msg1 = (double)k->list[k->at][0];
  *msg2 = (double)k->list[k->at][1];
  *msg3 = (double)k->list[k->at++][2];
  return 1;
}

static inline int jsfx_receive(jsfx_keys* k, double* offset, double* msg1, double* msg23) {
  double data1, data2;
  if (!jsfx_receive3(k,offset,msg1,&data1,&data2)) return 0;
  *msg23 = data1 + 256.0 * data2;
  return 1;
}

//---------- midi out. a note that begins gets one of 16 places, and gives it back when it ends

typedef struct { int notes[16]; int next; } jsfx_sent;

// which place this message is for, or -1 if it isn't a note, and -2 if there is nothing to end

static inline int jsfx_place(jsfx_sent* s, double msg1, double msg2, double msg3) {
  const int status = (int)jsfx_whole(msg1) & 0xf0, note = 1 + ((int)jsfx_whole(msg1) & 15) * 128 + ((int)jsfx_whole(msg2) & 127);
  if ((status != 0x80) && (status != 0x90)) return -1;
  const int is_on = (status == 0x90) && (((int)jsfx_whole(msg3) & 127) > 0);
  for (int i=0; i<16; i++) if (s->notes[i] == note) { if (!is_on) s->notes[i] = 0; return i; }
  if (!is_on) return -2;
  int place = -1;
  for (int i=0; i<16; i++) if (!s->notes[i]) { place = i; break; }
  if (place < 0) { place = s->next; s->next = (s->next + 1) & 15; }         // all are in use, so one of them ends
  s->notes[place] = note;
  return place;
}

//---------- a screen with points

enum { jsfx_most_texts = 48 };

typedef struct {
  double x, y, r, g, b, a, clear;
  int w, h, count, is_drawn, is_cleared;
  struct { float x, y, r, g, b, a; char text[32]; } texts[jsfx_most_texts];
} jsfx_pen;

static inline unsigned int jsfx_part(double x) { return (x > 0.0) ? (x < 1.0) ? (unsigned int)(x * 255.0 + 0.5) : 255u : 0u; }

static inline void jsfx_begin(jsfx_pen* p, unsigned int* points, int w, int h) {
  if (!p->w) {                                                               // the first time
    p->r = p->g = p->b = p->a = 1.0;
    for (int i=0; i<w*h; i++) points[i] = 0xff000000u;
  }
  p->w = w;
  p->h = h;
  p->is_drawn = p->is_cleared = 0;
}

// the old picture is cleared when the script begins to draw, and not before. many scripts draw only when something has changed

static inline void jsfx_clear(jsfx_pen* p, unsigned int* points) {
  if (!p->is_drawn) p->count = 0;
  p->is_drawn = 1;
  if (p->is_cleared) return;
  p->is_cleared = 1;
  if (p->clear <= -1.0) return;                                              // the script wants to keep what is there
  const unsigned int c = 0xff000000u | (unsigned int)jsfx_whole((p->clear > 0.0) ? p->clear : 0.0);
  for (int i=0; i<p->w*p->h; i++) points[i] = c;
}

static inline void jsfx_point(const jsfx_pen* p, unsigned int* points, int x, int y, double r, double g, double b) {
  if ((x < 0) || (y < 0) || (x >= p->w) || (y >= p->h)) return;
  unsigned int* to = &points[y * p->w + x];
  const double a = (p->a > 0.0) ? (p->a < 1.0) ? p->a : 1.0 : 0.0;
  if (a >= 1.0) { *to = 0xff000000u | jsfx_part(r) | (jsfx_part(g) << 8) | (jsfx_part(b) << 16); return; }
  const double part = 1.0 / 255.0;
  *to = 0xff000000u | jsfx_part((double)(*to & 255) * part * (1.0 - a) + r * a) | (jsfx_part((double)((*to >> 8) & 255) * part * (1.0 - a) + g * a) << 8)
    | (jsfx_part((double)((*to >> 16) & 255) * part * (1.0 - a) + b * a) << 16);
}

static inline int jsfx_place_on(double x) { return (x > -30000.0) ? (x < 30000.0) ? (int)floor(x) : 30000 : -30000; }

static inline void jsfx_setpixel(jsfx_pen* p, unsigned int* points, double r, double g, double b) { jsfx_clear(p,points); jsfx_point(p,points,jsfx_place_on(p->x),jsfx_place_on(p->y),r,g,b); }

static inline void jsfx_getpixel(const jsfx_pen* p, const unsigned int* points, double* r, double* g, double* b) {
  const int x = jsfx_place_on(p->x), y = jsfx_place_on(p->y);
  const unsigned int c = ((x < 0) || (y < 0) || (x >= p->w) || (y >= p->h)) ? 0u : points[y * p->w + x];
  *r = (double)(c & 255) / 255.0;
  *g = (double)((c >> 8) & 255) / 255.0;
  *b = (double)((c >> 16) & 255) / 255.0;
}

static inline void jsfx_line(jsfx_pen* p, unsigned int* points, double x1, double y1, double x2, double y2) {
  jsfx_clear(p,points);
  const double most = fmax(fabs(x2 - x1),fabs(y2 - y1));
  const int steps = (most < 8000.0) ? (int)most : 8000;
  for (int i=0; i<=steps; i++) {
    const double at = steps ? (double)i / (double)steps : 0.0;
    jsfx_point(p,points,jsfx_place_on(x1 + (x2 - x1) * at),jsfx_place_on(y1 + (y2 - y1) * at),p->r,p->g,p->b);
  }
}

static inline void jsfx_lineto(jsfx_pen* p, unsigned int* points, double x, double y) { jsfx_line(p,points,p->x,p->y,x,y); p->x = x; p->y = y; }

static inline void jsfx_rect(jsfx_pen* p, unsigned int* points, double x, double y, double w, double h) {
  jsfx_clear(p,points);
  int x1 = jsfx_place_on(x), y1 = jsfx_place_on(y), x2 = jsfx_place_on(x + w), y2 = jsfx_place_on(y + h);
  if (x1 < 0) x1 = 0;
  if (y1 < 0) y1 = 0;
  if (x2 > p->w) x2 = p->w;
  if (y2 > p->h) y2 = p->h;
  for (int j=y1; j<y2; j++) for (int i=x1; i<x2; i++) jsfx_point(p,points,i,j,p->r,p->g,p->b);
}

static inline void jsfx_rectto(jsfx_pen* p, unsigned int* points, double x, double y) {
  jsfx_rect(p,points,fmin(p->x,x),fmin(p->y,y),fabs(x - p->x),fabs(y - p->y));
  p->x = x;
  p->y = y;
}

static inline void jsfx_circle(jsfx_pen* p, unsigned int* points, double x, double y, double radius, double fill) {
  jsfx_clear(p,points);
  const int most = (fabs(radius) < 4000.0) ? (int)(fabs(radius) + 1.0) : 4000;
  const double inside = radius - 1.0;
  for (int j=-most; j<=most; j++) for (int i=-most; i<=most; i++) {
    const double far = (double)(i * i + j * j);
    if ((far <= radius * radius) && ((fill != 0.0) || (far > inside * inside))) jsfx_point(p,points,jsfx_place_on(x) + i,jsfx_place_on(y) + j,p->r,p->g,p->b);
  }
}

// letters are 8 points wide, and are drawn on top of the points afterwards

static inline void jsfx_text(jsfx_pen* p, const char* text) {
  const int length = (int)strlen(text);
  if (!p->is_drawn) p->count = 0;
  p->is_drawn = 1;                                                           // the points are cleared in jsfx_show, if nothing else does it
  if (p->count < jsfx_most_texts) {
    const int i = p->count++;
    p->texts[i].x = (float)p->x; p->texts[i].y = (float)p->y;
    p->texts[i].r = (float)p->r; p->texts[i].g = (float)p->g; p->texts[i].b = (float)p->b; p->texts[i].a = (float)p->a;
    const int most = (int)sizeof(p->texts[i].text) - 1, many = (length < most) ? length : most;
    memcpy(p->texts[i].text,text,(size_t)many);
    p->texts[i].text[many] = 0;
  }
  p->x += 8.0 * (double)length;
}

static inline void jsfx_char(jsfx_pen* p, double c) { const char text[2] = { ((c >= 32.0) && (c < 127.0)) ? (char)c : ' ', 0 }; jsfx_text(p,text); }

static inline void jsfx_number(jsfx_pen* p, double value, double digits) {        // without printf, so it is a point in all languages
  char text[32], back[24];
  int decimals = (digits > 0.0) ? (digits < 6.0) ? (int)digits : 6 : 0, at = 0, count = 0;
  double more = fmin(fabs(value),1e9) + 0.0;
  int64_t whole = 1;
  for (int i=0; i<decimals; i++) whole *= 10;
  int64_t number = (more == more) ? (int64_t)(more * (double)whole + 0.5) : 0;
  if ((value < 0.0) && number) text[at++] = '-';
  while ((number || (count <= decimals)) && (count < 20)) {
    if (decimals && (count == decimals)) { back[count++] = '.'; decimals = -1; continue; }
    back[count++] = (char)('0' + number % 10);
    number /= 10;
    if ((decimals <= 0) && !number) break;
  }
  while (count > 0) text[at++] = back[--count];
  text[at] = 0;
  jsfx_text(p,text);
}

#define jsfx_show(pen,points) do { \
    if ((pen)->is_drawn) jsfx_clear(pen,points); \
    gfx_pixels(points,(pen)->w,(pen)->h,0,0,gfx_w,gfx_h,0); \
    const float jsfx_wide = gfx_w / (float)(pen)->w, jsfx_high = gfx_h / (float)(pen)->h; \
    for (int jsfx_i=0; jsfx_i<(pen)->count; jsfx_i++) { \
      gfx_color((pen)->texts[jsfx_i].r,(pen)->texts[jsfx_i].g,(pen)->texts[jsfx_i].b,(pen)->texts[jsfx_i].a); \
      gfx_text((pen)->texts[jsfx_i].x * jsfx_wide,((pen)->texts[jsfx_i].y + 8.0f) * jsfx_high,11.0f * jsfx_high,-1,(pen)->texts[jsfx_i].text); \
    } \
  } while (0)
