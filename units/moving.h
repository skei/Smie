// moving: pictures on wires. a module that has a pin with the type picture gets this unit by itself
//
//   a picture is 128 x 128 points, with red, green, blue and light, each from 0 to 1. the wire is a pointer to the newest one, so it costs nothing to
//   send it to many modules. it is 0 when nothing is connected, and all of these can take that: then it is black
//
//     in->now         the newest picture that is finished, and in->before is the one before it
//     in->part        0 to 1, how long it is since the newest one came. so the sound can glide from the old to the new
//     in->count       another number each time there is a new one
//
//   to read one:      float x = moving_read(in,moving_light,x,y);            glides between the points, and from the old picture to the new. x and y are
//                                                                            0 to 1, and outside of that the same picture begins again. y is 0 at the top
//                     moving_smooth(in,color,x,y)                            the same with softer curves between the points, for a sound
//                     const float* point = moving_point(in,x,y);             the nearest point in the newest one: point[moving_red] and so on
//                     float rgb[3]; moving_rgb(in,x,y,rgb);                  between the points in the newest one
//
//   to make one:      a few points in each sample, so nothing has to wait, and there is always the same picture at the same place in the song
//     state:          moving_maker maker;
//     sample:         moving_work work = moving_begin(&s.maker,sr,30.0f);    30 pictures each second
//                     moving_work work = moving_with(&s.maker,in,sr);        or as many as the ones that come in, and one picture later
//                     if (work.is_new) ...                                   the first points of a new picture. keep here what must be the same in all of it
//                     for (int i=work.first; i<work.last; i++) moving_set(&s.maker,i,red,green,blue);           moving_x(i) and moving_y(i) are where it is
//                     out = moving_end(&s.maker);
//     gfx:            moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);             (needs the unit gfx too)
//
//   to show one that comes in, in a module that makes none:
//     state:          moving_look look;
//     sample:         moving_see(&s.look,in);
//     gfx:            moving_show(gfx,&s.look,0,0,gfx_w,gfx_h);

enum { moving_size = 128, moving_all = 128 * 128 };
enum { moving_red, moving_green, moving_blue, moving_light };

typedef struct {
  const float (*now)[4];
  const float (*before)[4];
  float part;
  int   count;
} moving_picture;

typedef struct {
  float points[3][moving_all][4];         // the newest, the one before it, and the one that is made now
  moving_picture made;
  double place;                           // 0 to 1, for a clock of its own
  float last;                             // where the one that comes in was, in the sample before
  int   which, at, count, seen, done;
} moving_maker;

typedef struct { int first, last, is_new; } moving_work;
typedef struct { unsigned int pixels[moving_all]; int at, seen; } moving_look;

//---------- reading

static inline float moving_part(float x) { const float part = x - floorf(x); return (part < 1.0f) ? part : 0.0f; }
static inline float moving_x(int point) { return ((float)(point % moving_size) + 0.5f) / (float)moving_size; }
static inline float moving_y(int point) { return ((float)(point / moving_size) + 0.5f) / (float)moving_size; }

static inline const float* moving_point(const moving_picture* p, float x, float y) {
  static const float black[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
  if (!p) return black;
  return p->now[((int)(moving_part(y) * (float)moving_size) & (moving_size - 1)) * moving_size + ((int)(moving_part(x) * (float)moving_size) & (moving_size - 1))];
}

// which four points are around x,y, and how much of each

typedef struct { int at[4]; float much[4]; } moving_four;

static inline moving_four moving_around(float x, float y) {
  const float px = moving_part(x - 0.5f / (float)moving_size) * (float)moving_size, py = moving_part(y - 0.5f / (float)moving_size) * (float)moving_size;
  const int mask = moving_size - 1, x0 = (int)px & mask, y0 = (int)py & mask, x1 = (x0 + 1) & mask, y1 = (y0 + 1) & mask;
  const float a = px - floorf(px), b = py - floorf(py);
  const moving_four four = { { y0 * moving_size + x0, y0 * moving_size + x1, y1 * moving_size + x0, y1 * moving_size + x1 }, { (1.0f - a) * (1.0f - b), a * (1.0f - b), (1.0f - a) * b, a * b } };
  return four;
}

static inline float moving_sum(const float (*points)[4], const moving_four* f, int color) {
  return points[f->at[0]][color] * f->much[0] + points[f->at[1]][color] * f->much[1] + points[f->at[2]][color] * f->much[2] + points[f->at[3]][color] * f->much[3];
}

static inline float moving_read(const moving_picture* p, int color, float x, float y) {
  if (!p) return 0.0f;
  const moving_four four = moving_around(x,y);
  const float before = moving_sum(p->before,&four,color);
  return before + (moving_sum(p->now,&four,color) - before) * p->part;
}

static inline void moving_rgb(const moving_picture* p, float x, float y, float* rgb) {
  rgb[0] = rgb[1] = rgb[2] = 0.0f;
  if (!p) return;
  const moving_four four = moving_around(x,y);
  for (int i=0; i<3; i++) rgb[i] = moving_sum(p->now,&four,i);
}

static inline float moving_smooth(const moving_picture* p, int color, float x, float y) {
  if (!p) return 0.0f;
  const float px = moving_part(x - 0.5f / (float)moving_size) * (float)moving_size, py = moving_part(y - 0.5f / (float)moving_size) * (float)moving_size;
  const int ix = (int)px, iy = (int)py, mask = moving_size - 1;
  const float part[2] = { px - (float)ix, py - (float)iy };
  float much[2][4];
  for (int i=0; i<2; i++) {                                  // a soft curve through 4 x 4 points, that never goes over or under them
    const float a = part[i], b = 1.0f - a;
    much[i][0] = b * b * b / 6.0f;
    much[i][1] = (3.0f * a * a * a - 6.0f * a * a + 4.0f) / 6.0f;
    much[i][2] = (3.0f * b * b * b - 6.0f * b * b + 4.0f) / 6.0f;
    much[i][3] = a * a * a / 6.0f;
  }
  float sum = 0.0f;
  for (int j=0; j<4; j++) {
    const int row = ((iy + j - 1) & mask) * moving_size;
    float line = 0.0f;
    for (int i=0; i<4; i++) {
      const int at = row + ((ix + i - 1) & mask);
      line += much[0][i] * (p->before[at][color] + (p->now[at][color] - p->before[at][color]) * p->part);
    }
    sum += much[1][j] * line;
  }
  return sum;
}

//---------- making

static inline moving_work moving_range(moving_maker* m, int last) {
  if (last > moving_all) last = moving_all;
  if (last < m->at) last = m->at;
  const moving_work work = { m->at, last, (m->at == 0) && (last > 0) };
  m->at = last;
  return work;
}

static inline moving_work moving_begin(moving_maker* m, float sr, float each_second) {
  const float most = each_second / sr;
  m->place += (double)((most < 1.0f) ? most : 1.0f);
  if (m->place >= 1.0) { m->place -= 1.0; m->made.part = 0.0f; return moving_range(m,moving_all); }
  m->made.part = (float)m->place;
  return moving_range(m,(int)(m->place * (double)moving_all));
}

static inline moving_work moving_with(moving_maker* m, const moving_picture* in, float sr) {
  if (!in) return moving_begin(m,sr,30.0f);
  const int is_new = (in->count != m->seen);
  const float next = 2.0f * in->part - m->last;              // where it is in the next sample. all points are ready before a new one comes in
  const moving_work nothing = { 0, 0, 0 };
  m->seen = in->count;
  m->last = in->part;
  m->place = (double)in->part;
  m->made.part = in->part;
  if (is_new) {
    const int is_late = !m->done && (m->at > 0);
    m->done = 0;
    return moving_range(m,is_late ? moving_all : (int)(in->part * (float)moving_all));
  }
  if (m->done) { m->made.part = 0.0f; return nothing; }        // this one is ready, and waits for the next to begin
  if (next >= 0.9999f) m->done = 1;
  return moving_range(m,m->done ? moving_all : (int)(next * (float)moving_all));
}

static inline float moving_limit(float x) { return !(x > 1e-6f) ? 0.0f : (x < 1.0f) ? x : 1.0f; }

static inline void moving_set(moving_maker* m, int point, float red, float green, float blue) {
  float* to = m->points[m->which][point];
  to[moving_red]   = moving_limit(red);
  to[moving_green] = moving_limit(green);
  to[moving_blue]  = moving_limit(blue);
  to[moving_light] = 0.299f * to[moving_red] + 0.587f * to[moving_green] + 0.114f * to[moving_blue];
}

static inline const moving_picture* moving_end(moving_maker* m) {
  if (m->at >= moving_all) {                                 // it is finished, and the oldest one is used for the next
    m->at = 0;
    m->which = (m->which + 1) % 3;
    m->count++;
    m->made.part = 0.0f;
  }
  m->made.now = (const float (*)[4])m->points[(m->which + 2) % 3];
  m->made.before = (const float (*)[4])m->points[(m->which + 1) % 3];
  m->made.count = m->count;
  return &m->made;
}

// the last picture this one made itself, for a module where it goes around. 0 to 1, as moving_rgb

static inline void moving_last(const moving_maker* m, float x, float y, float* rgb) {
  const moving_four four = moving_around(x,y);
  for (int i=0; i<3; i++) rgb[i] = moving_sum((const float (*)[4])m->points[(m->which + 2) % 3],&four,i);
}

//---------- colors. 0 is red, 0.33 is green, 0.67 is blue

static inline void moving_hue(float hue, float strong, float light, float* rgb) {
  for (int i=0; i<3; i++) {
    const float x = fabsf(6.0f * moving_part(hue + (float)((3 - i) % 3) / 3.0f) - 3.0f) - 1.0f;
    rgb[i] = light * (1.0f - strong + strong * ((x < 0.0f) ? 0.0f : (x < 1.0f) ? x : 1.0f));
  }
}

// turns the colors around, without changing how light it is much. c and d are the cosine and sine of how far

static inline void moving_turn_colors(float* rgb, float c, float d) {
  const float r = rgb[0], g = rgb[1], b = rgb[2], third = (1.0f - c) / 3.0f, side = 0.57735f * d;
  rgb[0] = r * (c + third) + g * (third - side) + b * (third + side);
  rgb[1] = r * (third + side) + g * (c + third) + b * (third - side);
  rgb[2] = r * (third - side) + g * (third + side) + b * (c + third);
}

//---------- showing

static inline unsigned int moving_pixel(const float* point) {
  return (unsigned int)(255.0f * point[0] + 0.5f) | ((unsigned int)(255.0f * point[1] + 0.5f) << 8) | ((unsigned int)(255.0f * point[2] + 0.5f) << 16) | 0xff000000u;
}

static inline void moving_see(moving_look* look, const moving_picture* in) {
  static const float black[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
  if (!in) {
    for (int i=0; i<8; i++) { look->pixels[look->at] = moving_pixel(black); look->at = (look->at + 1) % moving_all; }
    look->seen = -1;
    return;
  }
  int last = (int)(in->part * (float)moving_all);
  if (in->count != look->seen) { look->seen = in->count; look->at = 0; }
  if (last > moving_all) last = moving_all;
  for (int i=look->at; i<last; i++) look->pixels[i] = moving_pixel(in->now[i]);
  if (last > look->at) look->at = last;
}

// 0 to 1, for a color in a picture that is shown

static inline float moving_seen(const moving_look* look, int color, float x, float y) {
  const unsigned int p = look->pixels[((int)(moving_part(y) * (float)moving_size) & (moving_size - 1)) * moving_size + ((int)(moving_part(x) * (float)moving_size) & (moving_size - 1))];
  const float r = (float)(p & 255) / 255.0f, g = (float)((p >> 8) & 255) / 255.0f, b = (float)((p >> 16) & 255) / 255.0f;
  return (color == moving_red) ? r : (color == moving_green) ? g : (color == moving_blue) ? b : 0.299f * r + 0.587f * g + 0.114f * b;
}

#define moving_show(gfx,look,x,y,w,h) gfx_pixels((look)->pixels,moving_size,moving_size,x,y,w,h,1)

#define moving_draw(gfx,maker,x,y,w,h) do { \
    unsigned int moving_pixels[moving_all]; \
    const float (*moving_from)[4] = (const float (*)[4])(maker)->points[((maker)->which + 2) % 3]; \
    for (int moving_i=0; moving_i<moving_all; moving_i++) moving_pixels[moving_i] = moving_pixel(moving_from[moving_i]); \
    gfx_pixels(moving_pixels,moving_size,moving_size,x,y,w,h,1); \
  } while (0)
