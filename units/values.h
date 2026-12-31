// values: tables of numbers on wires. a module that has a pin with the type values gets this unit by itself
//
//   a table has one or more rows, and each row has the same number of numbers. bars, a wave or an envelope is one row. a path is two: x in the first and
//   y in the second. a landscape is many rows of heights. the numbers are usually 0 to 1. the wire is a pointer, so it costs nothing to send it to many
//   modules. it is 0 when nothing is connected, and all of these can take that
//
//     in->now         the newest numbers, one row after the other. in->before is the ones they glide from
//     in->part        0 to 1, how far from before to now
//     in->rows        and in->size, how many numbers there are in a row
//     in->count       another number each time something is new
//
//   to read one:      float x = values_read(in,row,at);           at is 0 to 1, from the first number to the last, on a line between them
//                     values_step(in,row,at)                      the same, but like steps: the number that place belongs to
//                     values_wave(in,row,at)                      goes around: after the last comes the first again
//                     values_land(in,x,y)                         between the rows too, and around in both directions
//                     values_number(in,row,i)                     number i, or 0 if there isn't so many
//                     if (values_is_new(in,&s.seen)) ...          something is new, or another wire is connected. s.seen is an int in state:
//                     values_list(in,row,list,32);                a row with as many numbers as you want, without the glide. use it after values_is_new
//                     values_copy(in,list,most,&rows,&size)       all of it, without the glide
//
//   these can only be used in sample:, as other wires with sound. a module that changes many numbers copies them there, and does the work in block:
//
//   to make one:      state:   values_maker maker; float room[2 * 32];            twice as much room as there are numbers
//                     block:   values_give(&s.maker,s.room,list,1,32);            what is in list is sent, if it is new. it can be called as often as you like
//                     sample:  out = values_end(&s.maker,s.room,sr);                glides from the old numbers to the new in 5 ms, so nothing clicks
//
//   to show one:      state:   values_look look;                                  the picture is drawn at another time, so it needs a copy
//                     sample:  values_see(&s.look,in);
//                     gfx:     values_show(gfx,&s.look,0,0,gfx_w,gfx_h);          bars, a path or a landscape. (needs the unit gfx too)

typedef struct {
  const float* now;
  const float* before;
  float part;
  int   rows, size;
  int   count;
} values_table;

typedef struct {
  values_table made;
  int rows, size, count;
  float part;
} values_maker;

enum { values_look_rows = 48, values_look_size = 64 };
typedef struct { float list[values_look_rows * values_look_size]; int rows, size, seen; } values_look;

//---------- reading

static inline float values_limit(float x) { return !(x > 0.0f) ? 0.0f : (x < 1.0f) ? x : 1.0f; }
static inline float values_part(float x) { const float part = x - floorf(x); return ((part >= 0.0f) && (part < 1.0f)) ? part : 0.0f; }

static inline float values_get(const values_table* in, int i) {
  return (in->part >= 1.0f) ? in->now[i] : in->before[i] + (in->now[i] - in->before[i]) * in->part;
}

static inline float values_number(const values_table* in, int row, int i) {
  return (in && (row >= 0) && (row < in->rows) && (i >= 0) && (i < in->size)) ? values_get(in,row * in->size + i) : 0.0f;
}

static inline float values_read(const values_table* in, int row, float at) {
  if (!in || (row < 0) || (row >= in->rows)) return 0.0f;
  const float place = values_limit(at) * (float)(in->size - 1);
  const int i = (int)place, from = row * in->size;
  const float a = values_get(in,from + i);
  return (i + 1 < in->size) ? a + (values_get(in,from + i + 1) - a) * (place - (float)i) : a;
}

static inline float values_step(const values_table* in, int row, float at) {
  if (!in || (row < 0) || (row >= in->rows)) return 0.0f;
  const int i = (int)(values_limit(at) * (float)in->size);
  return values_get(in,row * in->size + ((i < in->size) ? i : in->size - 1));
}

static inline float values_wave(const values_table* in, int row, float at) {
  if (!in || (row < 0) || (row >= in->rows)) return 0.0f;
  const float place = values_part(at) * (float)in->size;
  int i = (int)place;
  if (i >= in->size) i = in->size - 1;
  const float a = values_get(in,row * in->size + i);
  return a + (values_get(in,row * in->size + ((i + 1 < in->size) ? i + 1 : 0)) - a) * (place - (float)i);
}

static inline float values_land(const values_table* in, float x, float y) {
  if (!in) return 0.0f;
  const float place = values_part(y) * (float)in->rows;
  int row = (int)place;
  if (row >= in->rows) row = in->rows - 1;
  const float a = values_wave(in,row,x);
  return (in->rows > 1) ? a + (values_wave(in,(row + 1 < in->rows) ? row + 1 : 0,x) - a) * (place - (float)row) : a;
}

static inline int values_is_new(const values_table* in, int* seen) {
  const int count = in ? in->count : -1;                     // 0 is when the module begins
  if (count == *seen) return 0;
  *seen = count;
  return 1;
}

// from a list with one number of them to a list with another. more: on a line between them. fewer: the middle of the ones each is made from

static inline void values_fit(const float* from, int count, float* list, int size) {
  if (size == count) { for (int i=0; i<size; i++) list[i] = from[i]; return; }
  for (int i=0; i<size; i++) {
    if (size > count) {
      const float place = (float)(i * (count - 1)) / (float)(size - 1);
      const int j = (int)place;
      list[i] = (j + 1 < count) ? from[j] + (from[j + 1] - from[j]) * (place - (float)j) : from[count - 1];
      continue;
    }
    const int first = i * count / size, last = (i + 1) * count / size;
    float sum = 0.0f;
    for (int j=first; j<last; j++) sum += from[j];
    list[i] = sum / (float)(last - first);
  }
}

static inline void values_list(const values_table* in, int row, float* list, int size) {
  if (in && (row >= 0) && (row < in->rows)) values_fit(in->now + row * in->size,in->size,list,size);
  else for (int i=0; i<size; i++) list[i] = 0.0f;
}

// most: how many numbers there is room for. if there are more, the rows are shorter, and then some rows are left out

static inline void values_copy(const values_table* in, float* list, int most, int* rows, int* size) {
  *rows = *size = 0;
  if (!in) return;
  *rows = (in->rows < most) ? in->rows : most;
  *size = (in->size < most / *rows) ? in->size : most / *rows;
  for (int row=0; row<*rows; row++) values_fit(in->now + row * in->size,in->size,list + row * *size,*size);
}

//---------- making

static inline void values_give(values_maker* m, float* room, const float* list, int rows, int size) {
  const int all = rows * size;
  float* now = room;
  float* before = room + all;
  if ((m->rows != rows) || (m->size != size)) {              // there is nothing to glide from
    m->rows = rows;
    m->size = size;
    for (int i=0; i<all; i++) before[i] = now[i] = isfinite(list[i]) ? list[i] : 0.0f;
    m->part = 1.0f;
    m->count = m->count ? m->count + 1 : (int)(((uintptr_t)m >> 4) & 0xfffffu) * 1024 + 1;       // so two makers never have the same
    return;
  }
  if (memcmp(now,list,sizeof(float) * (size_t)all) == 0) return;
  for (int i=0; i<all; i++) {
    before[i] += (now[i] - before[i]) * m->part;             // from where it was just now
    now[i] = isfinite(list[i]) ? list[i] : 0.0f;
  }
  m->part = 0.0f;
  m->count++;
}

static inline const values_table* values_end(values_maker* m, float* room, float sr) {
  if (m->rows < 1) return 0;
  if (m->part < 1.0f) { m->part += 200.0f / sr; if (m->part > 1.0f) m->part = 1.0f; }
  m->made.now = room;
  m->made.before = room + m->rows * m->size;
  m->made.part = m->part;
  m->made.rows = m->rows;
  m->made.size = m->size;
  m->made.count = m->count;
  return &m->made;
}

//---------- showing

static inline void values_see(values_look* look, const values_table* in) {
  if (!values_is_new(in,&look->seen)) return;
  if (!in) { look->rows = look->size = 0; return; }
  const int rows = (in->rows < values_look_rows) ? in->rows : values_look_rows, size = (in->size < values_look_size) ? in->size : values_look_size;
  for (int row=0; row<rows; row++) {
    const int from = row * in->rows / rows;
    for (int i=0; i<size; i++) look->list[row * size + i] = in->now[from * in->size + ((size > 1) ? i * (in->size - 1) / (size - 1) : 0)];
  }
  look->rows = rows;
  look->size = size;
}

// how high a number is in the picture. below 0 it goes down from the middle

static inline float values_least(const values_look* look) { for (int i=0; i<look->rows*look->size; i++) if (look->list[i] < 0.0f) return -1.0f; return 0.0f; }

#define values_show(gfx,look,x,y,w,h) do { \
    const values_look* v_l = (look); \
    const float v_x = (x), v_y = (y), v_w = (w), v_h = (h), v_least = values_least(v_l); \
    gfx_theme(gfx_back,1.0f); \
    gfx_rect(v_x,v_y,v_w,v_h); \
    if (v_l->rows == 1) { \
      const float v_step = v_w / (float)v_l->size, v_zero = (v_least < 0.0f) ? v_y + 0.5f * v_h : v_y + v_h; \
      gfx_theme(gfx_accent,0.85f); \
      for (int v_i=0; v_i<v_l->size; v_i++) { \
        const float v_up = fminf(fmaxf(v_l->list[v_i],v_least),1.0f) * ((v_least < 0.0f) ? 0.5f : 1.0f) * (v_h - 2.0f); \
        gfx_rect(v_x + (float)v_i * v_step,(v_up >= 0.0f) ? v_zero - v_up : v_zero,(v_step > 3.0f) ? v_step - 1.0f : v_step,fmaxf(fabsf(v_up),1.0f)); \
      } \
    } \
    if (v_l->rows == 2) { \
      gfx_begin(); \
      for (int v_i=0; v_i<v_l->size; v_i++) { \
        const float v_px = v_x + v_w * values_limit(v_l->list[v_i]), v_py = v_y + v_h * (1.0f - values_limit(v_l->list[v_l->size + v_i])); \
        if (v_i) gfx_to(v_px,v_py); else gfx_move(v_px,v_py); \
      } \
      gfx_theme(gfx_accent,1.0f); \
      gfx_width(2); \
      gfx_stroke(); \
    } \
    if (v_l->rows > 2) for (int v_row=0; v_row<v_l->rows; v_row++) for (int v_i=0; v_i<v_l->size; v_i++) { \
      const float v_value = values_limit((v_l->list[v_row * v_l->size + v_i] - v_least) / (1.0f - v_least)); \
      if (v_value < 0.02f) continue; \
      gfx_theme(gfx_accent,v_value); \
      gfx_rect(v_x + v_w * (float)v_i / (float)v_l->size,v_y + v_h * (float)v_row / (float)v_l->rows,v_w / (float)v_l->size + 0.5f,v_h / (float)v_l->rows + 0.5f); \
    } \
  } while (0)
