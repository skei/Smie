// dynamics: the picture that compressor, gate and limiter have in common: how loud the sound was in the last seconds, from right to left.
// write "uses dynamics" in a module, and:
//
//   state:      dynamics_past past;
//   sample:     dynamics_add(&s.past,loud,left_out,right_out,less,sr);   loud: the level that the module listens to. less: what it takes away, in dB
//   gfx:        dynamics_draw(gfx,&s.past,x,y,w,h,low,high);             low and high are the dB at the bottom and at the top
//               dynamics_draw_less(gfx,&s.past,x,y,w,h,low,high);        what is taken away, from the top and down
//               dynamics_text(gfx,x,y,w,value,decimals,"dB");            a number with a little box behind it
//               dynamics_line(gfx,x1,x2,y,is_hot);                       a line that can be dragged
//               dynamics_handle(gfx,x,y,is_hot);                         a dot that can be dragged
//
//   dynamics_y(db,y,h,low,high) says where a level is, and dynamics_db(level) is the dB of it
//
//   or all of it in one: the sound, and a threshold as a line on it that can be dragged. for anything that waits until the sound is loud enough.
//               dynamics_level(gfx,&s.past,threshold,"dB threshold",x,y,w,h,low,high);                    in gfx:
//               dynamics_level_mouse(mouse,&threshold,-20.0f,h,low,high);                                 in mouse:. -20 is the usual value
//
// uses: drag

#define DYNAMICS_COUNT 256            // so many points in the picture
#define DYNAMICS_TIME  4.0f           // and so many seconds

typedef struct {
  float    loud[DYNAMICS_COUNT];
  float    out[DYNAMICS_COUNT];
  float    less[DYNAMICS_COUNT];
  float    most_loud;                 // since the last point
  float    most_out;
  float    most_less;
  float    count;
  uint32_t pos;
} dynamics_past;

static inline void dynamics_add(dynamics_past* past, float loud, float left, float right, float less, float sr) {
  float out = fmaxf(fabsf(left),fabsf(right));
  if (loud > past->most_loud) past->most_loud = loud;
  if (out > past->most_out) past->most_out = out;
  if (less > past->most_less) past->most_less = less;
  past->count += 1.0f;
  if (past->count < sr * (DYNAMICS_TIME / (float)DYNAMICS_COUNT)) return;
  past->loud[past->pos % DYNAMICS_COUNT] = past->most_loud;
  past->out[past->pos % DYNAMICS_COUNT] = past->most_out;
  past->less[past->pos % DYNAMICS_COUNT] = past->most_less;
  past->pos += 1u;
  past->most_loud = past->most_out = past->most_less = past->count = 0.0f;
}

static inline float dynamics_db(float level) { return 20.0f * log10f(level + 1e-6f); }

static inline float dynamics_y(float db, float y, float h, float low, float high) {
  float part = (high - db) / (high - low);
  return y + h * ((part > 0.0f) ? ((part < 1.0f) ? part : 1.0f) : 0.0f);
}

// the shape of one of the lists. the oldest is to the left

static inline void dynamics_shape(const gfx_canvas* gfx, const float* list, uint32_t pos, float x, float y, float w, float h, float low, float high) {
  gfx_begin();
  for (uint32_t i=1; i<DYNAMICS_COUNT; i++) {
    gfx_to(x + w * (float)(i - 1u) / (float)(DYNAMICS_COUNT - 2),dynamics_y(dynamics_db(list[(pos + i) % DYNAMICS_COUNT]),y,h,low,high));
  }
}

// what comes in is dim, and what comes out has the color

static inline void dynamics_draw(const gfx_canvas* gfx, const dynamics_past* past, float x, float y, float w, float h, float low, float high) {
  uint32_t pos = past->pos;
  gfx_width(1);
  for (float db=ceilf(low / 12.0f)*12.0f; db<high; db+=12.0f) {
    float at = dynamics_y(db,y,h,low,high);
    gfx_theme(gfx_dim,(db == 0.0f) ? 0.4f : 0.15f);
    gfx_line(x,at,x + w,at);
  }
  for (int i=0; i<2; i++) {
    dynamics_shape(gfx,i ? past->out : past->loud,pos,x,y,w,h,low,high);
    gfx_to(x + w,y + h);
    gfx_to(x,y + h);
    if (i) gfx_theme(gfx_accent,0.45f);
    else gfx_theme(gfx_dim,0.45f);
    gfx_fill();
  }
  dynamics_shape(gfx,past->out,pos,x,y,w,h,low,high);
  gfx_theme(gfx_accent,1.0f);
  gfx_width(1.2f);
  gfx_stroke();
}

static inline void dynamics_draw_less(const gfx_canvas* gfx, const dynamics_past* past, float x, float y, float w, float h, float low, float high) {
  uint32_t pos = past->pos;
  float most = 0.0f;
  for (int i=0; i<DYNAMICS_COUNT; i++) most = fmaxf(most,past->less[i]);
  if (most < 0.05f) return;
  gfx_begin();
  for (uint32_t i=1; i<DYNAMICS_COUNT; i++) {
    gfx_to(x + w * (float)(i - 1u) / (float)(DYNAMICS_COUNT - 2),dynamics_y(high - past->less[(pos + i) % DYNAMICS_COUNT],y,h,low,high) + 1.0f);
  }
  gfx_theme(gfx_second,1.0f);
  gfx_width(1.5f);
  gfx_stroke();
}

static inline void dynamics_line(const gfx_canvas* gfx, float x1, float x2, float y, int is_hot) {
  gfx_theme(gfx_bright,is_hot ? 1.0f : 0.7f);
  gfx_width(is_hot ? 2.0f : 1.2f);
  gfx_line(x1,y,x2,y);
}

static inline void dynamics_handle(const gfx_canvas* gfx, float x, float y, int is_hot) {
  gfx_theme(gfx_back,1.0f);
  gfx_disc(x,y,is_hot ? 7.0f : 6.0f);
  gfx_theme(gfx_bright,1.0f);
  gfx_disc(x,y,is_hot ? 5.0f : 4.0f);
}

// x is the right side of it, and it stays inside of the picture, which is w wide

static inline void dynamics_text(const gfx_canvas* gfx, float x, float y, float w, float value, int decimals, const char* unit) {
  float wide = gfx_text_width(11.0f,unit) + 46.0f;
  if (x > w - 3.0f) x = w - 3.0f;
  if (x < wide + 3.0f) x = wide + 3.0f;
  if (y < 11.0f) y = 11.0f;
  gfx_theme(gfx_back,0.85f);
  gfx_rect(x - wide,y - 9.0f,wide,17.0f);
  gfx_theme(gfx_bright,1.0f);
  gfx_text(x - 4.0f,y + 4.0f,11.0f,1,unit);
  gfx_number(x - 8.0f - gfx_text_width(11.0f,unit),y + 4.0f,11.0f,1,value,decimals);
}

// the sound with a line on it. the whole picture can be dragged, so the line is easy to get hold of

static inline void dynamics_level(const gfx_canvas* gfx, const dynamics_past* past, float threshold, const char* text, float x, float y, float w, float h, float low, float high) {
  const float line = dynamics_y(threshold,y,h,low,high);
  const int is_hot = drag_hot(gfx,1);
  gfx_theme(gfx_back,1.0f);
  gfx_rect(x,y,w,h);
  dynamics_draw(gfx,past,x,y,w,h,low,high);
  dynamics_draw_less(gfx,past,x,y,w,h,low,high);
  dynamics_line(gfx,x,x + w,line,is_hot);
  dynamics_handle(gfx,x + w - 5.0f,line,is_hot);
  if (is_hot) dynamics_text(gfx,x + w - 14.0f,(line > y + 24.0f) ? line - 13.0f : line + 14.0f,x + w,threshold,1,text);
}

static inline int dynamics_level_mouse(gfx_mouse* mouse, float* threshold, float usual, float h, float low, float high) {
  drag_begin(mouse,1);
  return drag_value(mouse,1,threshold,usual,mouse->move_y * (low - high) / h);
}
