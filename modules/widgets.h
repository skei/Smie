// widgets: things to drag in a picture, without any sound in them. for xy_pad, range, bend and curve_points, and for your own.
// write "uses gfx widgets" in a module. in all of them x, y, w and h say where in the picture it is, keep is mouse_keep, and the
// functions for mouse: give back 1 when something was changed. what the mouse is over, or drags, is called hot, and 0 is nothing.
//
//   a place with two directions. px and py are 0 to 1, and 0 is at the left and at the bottom
//     gfx:      widget_pad_draw(gfx,px,py,is_hot,x,y,w,h);
//     mouse:    px = widget_pad_x(mouse_x,x,w); py = widget_pad_y(mouse_y,y,h);
//
//   a path through some points, in a list of x, a list of y (32 of each), and how many there are. 0 is the one it begins with
//     state:    float tx[WIDGET_TABLE], ty[WIDGET_TABLE];                     the way through it, for sample:
//     block:    widget_path_table(xs,ys,count,is_closed,round,is_even,s.tx,s.ty);
//     sample:   px = widget_table_read(s.tx,place);                           place is 0 to 1
//     gfx:      hot = mouse_down ? mouse_keep[0] : mouse_over ? widget_path_at(xs,ys,count,mouse_x,mouse_y,x,y,w,h) : 0;
//               widget_path_draw(gfx,xs,ys,count,s.tx,s.ty,hot,x,y,w,h);
//     mouse:    widget_path_mouse(xs,ys,&count,is_closed,round,mouse_keep,mouse_x,mouse_y,mouse_begin,mouse_down,mouse_twice,x,y,w,h);
//
//   a curve through some points, from left to right, that can be bent between them. lists of x, y and bend (16 of each), and how many
//     sample:   out = widget_curve(xs,ys,bends,count,is_soft,in);             in and out are 0 to 1
//     gfx:      hot = ... widget_curve_at(xs,ys,bends,count,is_soft,mouse_x,mouse_y,x,y,w,h) ...
//               widget_curve_draw(gfx,xs,ys,bends,count,is_soft,now,hot,x,y,w,h);          now: the last in, or below 0
//     mouse:    widget_curve_mouse(xs,ys,bends,&count,is_soft,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_twice,mouse_shift,x,y,w,h);
//
//   a bar with two ends. from and to are 0 to 1
//     gfx:      hot = ... widget_range_at(from,to,mouse_x,x,w) ...            1 and 2 are the ends, and 3 all of it
//               widget_range_draw(gfx,from,to,hot,x,y,w,h);
//     mouse:    widget_range_mouse(&from,&to,mouse_keep,mouse_x,mouse_move_x,mouse_begin,mouse_down,mouse_twice,mouse_shift,x,w);
//
//   a row of numbers, to choose one of some patterns. a number that is dragged to another is copied there
//     gfx:      widget_numbers(gfx,8,shown,mouse_over || mouse_down,mouse_x,mouse_y,x,y,w,h);
//     mouse:    n = widget_number_at(8,mouse_x,mouse_y,x,y,w,h);              0 is the first, and -1 is none of them
//
//   small ones: widget_handle(gfx,x,y,is_hot) is a dot that can be dragged, widget_text(gfx,x,y,w,"text") a text in a box that stays inside of
//   a picture that is w wide, widget_bend(x,bend) goes from 0 to 1 and is bent (bend is -1 to 1), widget_grid(gfx,x,y,w,h,across,down)

#define WIDGET_POINTS 32              // the most in a path
#define WIDGET_CURVE  16              // the most in a curve
#define WIDGET_TABLE  257
#define WIDGET_NEAR   9.0f            // so close to a dot is on it

static inline float widget_limit(float x) { return (x > 0.0f) ? ((x < 1.0f) ? x : 1.0f) : 0.0f; }

//---------- small ones

static inline void widget_handle(const gfx_canvas* gfx, float x, float y, int is_hot) {
  gfx_theme(gfx_back,1.0f);
  gfx_disc(x,y,is_hot ? 7.0f : 5.5f);
  gfx_theme(gfx_bright,1.0f);
  gfx_disc(x,y,is_hot ? 5.0f : 3.5f);
}

static inline void widget_text(const gfx_canvas* gfx, float x, float y, float w, const char* text) {
  const float wide = gfx_text_width(11.0f,text) + 8.0f;
  if (x > w - wide - 2.0f) x = w - wide - 2.0f;
  if (x < 2.0f) x = 2.0f;
  if (y < 11.0f) y = 11.0f;
  gfx_theme(gfx_back,0.85f);
  gfx_rect(x,y - 9.0f,wide,17.0f);
  gfx_theme(gfx_bright,1.0f);
  gfx_text(x + 4.0f,y + 4.0f,11.0f,-1,text);
}

static inline void widget_grid(const gfx_canvas* gfx, float x, float y, float w, float h, int across, int down) {
  gfx_theme(gfx_back,1.0f);
  gfx_rect(x,y,w,h);
  gfx_width(1);
  for (int i=1; i<across; i++) { gfx_theme(gfx_dim,(2 * i == across) ? 0.4f : 0.18f); gfx_line(x + w * (float)i / (float)across,y,x + w * (float)i / (float)across,y + h); }
  for (int i=1; i<down; i++) { gfx_theme(gfx_dim,(2 * i == down) ? 0.4f : 0.18f); gfx_line(x,y + h * (float)i / (float)down,x + w,y + h * (float)i / (float)down); }
}

// above 0 it begins slowly (exponential), and below 0 it begins fast (logarithmic)

static inline float widget_bend(float x, float bend) {
  const float k = 8.0f * bend;
  if (fabsf(k) < 0.01f) return x;
  if (k > 0.0f) return (expf(k * (x - 1.0f)) - expf(-k)) / (1.0f - expf(-k));
  return (1.0f - expf(k * x)) / (1.0f - expf(k));
}

//---------- a place

static inline float widget_pad_x(float mouse_at, float x, float w) { return widget_limit((mouse_at - x) / w); }
static inline float widget_pad_y(float mouse_at, float y, float h) { return widget_limit(1.0f - (mouse_at - y) / h); }

static inline void widget_pad_draw(const gfx_canvas* gfx, float px, float py, int is_hot, float x, float y, float w, float h) {
  const float at_x = x + w * widget_limit(px), at_y = y + h * (1.0f - widget_limit(py));
  gfx_push();
  gfx_clip(x,y,w,h);
  gfx_width(1);
  gfx_theme(gfx_accent,is_hot ? 0.7f : 0.35f);
  gfx_line(at_x,y,at_x,y + h);
  gfx_line(x,at_y,x + w,at_y);
  if (is_hot) { gfx_theme(gfx_accent,0.7f); gfx_glow(at_x,at_y,34); }
  gfx_theme(gfx_accent,1.0f);
  gfx_disc(at_x,at_y,is_hot ? 9.0f : 7.0f);
  gfx_theme(gfx_bright,1.0f);
  gfx_disc(at_x,at_y,is_hot ? 5.0f : 3.0f);
  gfx_pop();
}

//---------- a path

typedef struct {
  float x[WIDGET_POINTS], y[WIDGET_POINTS];
  int   count;
} widget_path;

static inline widget_path widget_path_get(const float* xs, const float* ys, float count) {
  static const float first_x[5] = { 0.15f, 0.35f, 0.7f, 0.88f, 0.5f }, first_y[5] = { 0.35f, 0.85f, 0.75f, 0.3f, 0.12f };
  widget_path path;
  path.count = (int)(count + 0.5f);
  if (path.count > WIDGET_POINTS) path.count = WIDGET_POINTS;
  if (path.count < 1) {
    path.count = 5;
    for (int i=0; i<5; i++) { path.x[i] = first_x[i]; path.y[i] = first_y[i]; }
  }
  else for (int i=0; i<path.count; i++) { path.x[i] = xs[i]; path.y[i] = ys[i]; }
  return path;
}

// a place between two of the points. straight, or as softly as round says (catmull-rom)

static inline float widget_path_mix(const float* list, int count, int is_closed, float round, int i, float t) {
  int index[4];
  for (int j=0; j<4; j++) {
    const int at = i + j - 1;
    index[j] = is_closed ? ((at + count) % count) : (at < 0) ? 0 : (at >= count) ? count - 1 : at;
  }
  const float a = list[index[0]], b = list[index[1]], c = list[index[2]], d = list[index[3]];
  const float soft = b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
  const float straight = b + t * (c - b);
  return widget_limit(straight + round * (soft - straight));
}

// is_even: the same speed all the way. else it takes the same time from each point to the next

static inline void widget_path_table(const float* xs, const float* ys, float count, int is_closed, float round, int is_even, float* tx, float* ty) {
  const widget_path path = widget_path_get(xs,ys,count);
  const int parts = is_closed ? path.count : path.count - 1;
  float fine_x[513], fine_y[513], far[513];
  if (parts < 1) { for (int i=0; i<WIDGET_TABLE; i++) { tx[i] = path.x[0]; ty[i] = path.y[0]; } return; }
  for (int i=0; i<=512; i++) {
    const float place = (float)i / 512.0f * (float)parts;
    int part = (int)place;
    if (part >= parts) part = parts - 1;
    fine_x[i] = widget_path_mix(path.x,path.count,is_closed,round,part,place - (float)part);
    fine_y[i] = widget_path_mix(path.y,path.count,is_closed,round,part,place - (float)part);
    far[i] = i ? far[i - 1] + hypotf(fine_x[i] - fine_x[i - 1],fine_y[i] - fine_y[i - 1]) : 0.0f;
  }
  int at = 0;
  for (int i=0; i<WIDGET_TABLE; i++) {
    float place = 2.0f * (float)i;
    if (is_even && (far[512] > 1e-6f)) {
      const float want = far[512] * (float)i / (float)(WIDGET_TABLE - 1);
      while ((at < 511) && (far[at + 1] < want)) at++;
      place = (float)at + ((far[at + 1] > far[at]) ? widget_limit((want - far[at]) / (far[at + 1] - far[at])) : 0.0f);
    }
    int first = (int)place;
    if (first > 511) first = 511;
    tx[i] = fine_x[first] + (place - (float)first) * (fine_x[first + 1] - fine_x[first]);
    ty[i] = fine_y[first] + (place - (float)first) * (fine_y[first + 1] - fine_y[first]);
  }
}

static inline float widget_table_read(const float* table, float place) {
  const float at = widget_limit(place) * (float)(WIDGET_TABLE - 1);
  int i = (int)at;
  if (i > WIDGET_TABLE - 2) i = WIDGET_TABLE - 2;
  return table[i] + (at - (float)i) * (table[i + 1] - table[i]);
}

// the number of the point, from 1

static inline int widget_path_at(const float* xs, const float* ys, float count, float mx, float my, float x, float y, float w, float h) {
  const widget_path path = widget_path_get(xs,ys,count);
  float best = WIDGET_NEAR;
  int at = 0;
  for (int i=0; i<path.count; i++) {
    const float away = hypotf(x + w * path.x[i] - mx,y + h * (1.0f - path.y[i]) - my);
    if (away < best) { best = away; at = i + 1; }
  }
  return at;
}

static inline void widget_path_draw(const gfx_canvas* gfx, const float* xs, const float* ys, float count, const float* tx, const float* ty, int hot, float x, float y, float w, float h) {
  const widget_path path = widget_path_get(xs,ys,count);
  gfx_begin();
  for (int i=0; i<WIDGET_TABLE; i++) gfx_to(x + w * tx[i],y + h * (1.0f - ty[i]));
  gfx_theme(gfx_accent,0.8f);
  gfx_width(1.5f);
  gfx_stroke();
  for (int i=0; i<path.count; i++) widget_handle(gfx,x + w * path.x[i],y + h * (1.0f - path.y[i]),hot == i + 1);
}

// a point can be dragged. in an empty place there will be a new one, and a double-click on one takes it away

static inline int widget_path_mouse(float* xs, float* ys, float* count, int is_closed, float round, float* keep, float mx, float my, int begin, int down, int twice, float x, float y, float w, float h) {
  widget_path path = widget_path_get(xs,ys,*count);
  const float px = widget_pad_x(mx,x,w), py = widget_pad_y(my,y,h);
  if (begin) {
    keep[0] = (float)widget_path_at(xs,ys,*count,mx,my,x,y,w,h);
    if ((keep[0] < 0.5f) && (path.count < WIDGET_POINTS)) {           // it goes in where the path is nearest
      const int parts = is_closed ? path.count : path.count - 1;
      float best = 1e9f;
      int after = path.count;
      for (int i=0; i<parts; i++) for (int j=0; j<=16; j++) {
        const float t = (float)j / 16.0f;
        const float away = hypotf(w * (widget_path_mix(path.x,path.count,is_closed,round,i,t) - px),h * (widget_path_mix(path.y,path.count,is_closed,round,i,t) - py));
        if (away >= best) continue;
        best = away;
        after = (!is_closed && (i == 0) && (j == 0)) ? 0 : i + 1;
        if (!is_closed && (i == parts - 1) && (j == 16)) after = path.count;
      }
      for (int i=path.count; i>after; i--) { path.x[i] = path.x[i - 1]; path.y[i] = path.y[i - 1]; }
      path.count++;
      keep[0] = (float)(after + 1);
    }
  }
  const int at = (int)keep[0] - 1;
  if (!down || (at < 0) || (at >= path.count)) return 0;
  if (twice) {
    keep[0] = 0.0f;
    if (path.count <= 2) return 0;
    path.count--;
    for (int i=at; i<path.count; i++) { path.x[i] = path.x[i + 1]; path.y[i] = path.y[i + 1]; }
  }
  else { path.x[at] = px; path.y[at] = py; }
  for (int i=0; i<path.count; i++) { xs[i] = path.x[i]; ys[i] = path.y[i]; }
  *count = (float)path.count;
  return 1;
}

//---------- a curve

typedef struct {
  float x[WIDGET_CURVE], y[WIDGET_CURVE], bend[WIDGET_CURVE];
  int   count;
} widget_points;

static inline widget_points widget_curve_get(const float* xs, const float* ys, const float* bends, float count) {
  widget_points p;
  p.count = (int)(count + 0.5f);
  if (p.count > WIDGET_CURVE) p.count = WIDGET_CURVE;
  if (p.count < 2) {                                        // a straight line
    p.count = 2;
    p.y[0] = p.bend[0] = p.bend[1] = 0.0f;
    p.y[1] = 1.0f;
  }
  else for (int i=0; i<p.count; i++) { p.x[i] = xs[i]; p.y[i] = ys[i]; p.bend[i] = bends[i]; }
  p.x[0] = 0.0f;
  p.x[p.count - 1] = 1.0f;
  return p;
}

// how steep a soft curve is in a point. it never goes above or below the points beside it

static inline float widget_steep(const float* xs, const float* ys, int count, int i) {
  if ((i <= 0) || (i >= count - 1)) {
    const int a = (i <= 0) ? 0 : count - 2;
    return (ys[a + 1] - ys[a]) / fmaxf(xs[a + 1] - xs[a],1e-4f);
  }
  const float left_w = fmaxf(xs[i] - xs[i - 1],1e-4f), right_w = fmaxf(xs[i + 1] - xs[i],1e-4f);
  const float left = (ys[i] - ys[i - 1]) / left_w, right = (ys[i + 1] - ys[i]) / right_w;
  if (left * right <= 0.0f) return 0.0f;
  const float a = 2.0f * right_w + left_w, b = right_w + 2.0f * left_w;
  return (a + b) / (a / left + b / right);
}

// for lists where count is at least 2

static inline float widget_curve_find(const float* xs, const float* ys, const float* bends, int count, int is_soft, float in) {
  const float x = widget_limit(in);
  int i = 0;
  while ((i < count - 2) && (x >= ((i + 1 == count - 1) ? 1.0f : xs[i + 1]))) i++;
  const float x1 = i ? xs[i] : 0.0f, x2 = (i + 1 == count - 1) ? 1.0f : xs[i + 1], y1 = ys[i], y2 = ys[i + 1];
  const float wide = x2 - x1;
  if (wide < 1e-4f) return y2;
  const float t = widget_limit((x - x1) / wide);
  if (!is_soft) return y1 + (y2 - y1) * widget_bend(t,bends[i]);
  const float m1 = wide * widget_steep(xs,ys,count,i), m2 = wide * widget_steep(xs,ys,count,i + 1), t2 = t * t, t3 = t2 * t;
  return widget_limit((2.0f * t3 - 3.0f * t2 + 1.0f) * y1 + (t3 - 2.0f * t2 + t) * m1 + (3.0f * t2 - 2.0f * t3) * y2 + (t3 - t2) * m2);
}

static inline float widget_curve(const float* xs, const float* ys, const float* bends, float count, int is_soft, float in) {
  if (count < 1.5f) return widget_limit(in);
  return widget_curve_find(xs,ys,bends,(int)(count + 0.5f),is_soft,in);
}

static inline float widget_points_find(const widget_points* p, int is_soft, float in) { return widget_curve_find(p->x,p->y,p->bend,p->count,is_soft,in); }

// a point (from 1), or 101 and up for what is between two of them

static inline int widget_curve_at(const float* xs, const float* ys, const float* bends, float count, int is_soft, float mx, float my, float x, float y, float w, float h) {
  const widget_points p = widget_curve_get(xs,ys,bends,count);
  float best = WIDGET_NEAR;
  int at = 0;
  for (int i=0; i<p.count; i++) {
    const float away = hypotf(x + w * p.x[i] - mx,y + h * (1.0f - p.y[i]) - my);
    if (away < best) { best = away; at = i + 1; }
  }
  if (at || is_soft) return at;
  const float place = widget_limit((mx - x) / w);
  best = 1e9f;
  for (int i=-6; i<=6; i++) best = fminf(best,hypotf((float)i,y + h * (1.0f - widget_points_find(&p,0,place + (float)i / w)) - my));
  if (best > WIDGET_NEAR) return 0;
  for (int i=0; i<p.count-1; i++) if (place <= p.x[i + 1]) return 101 + i;
  return 0;
}

static inline void widget_curve_draw(const gfx_canvas* gfx, const float* xs, const float* ys, const float* bends, float count, int is_soft, float now, int hot, float x, float y, float w, float h) {
  const widget_points p = widget_curve_get(xs,ys,bends,count);
  for (int part=0; part<3; part++) {                        // below it, the line, and the piece that is hot
    const int from = (part == 2) ? hot - 101 : 0, to = (part == 2) ? hot - 100 : p.count - 1;
    if ((part == 2) && ((hot <= 100) || (to >= p.count))) continue;
    gfx_begin();
    if (part == 0) gfx_move(x,y + h);
    for (int i=from; i<to; i++) {                           // one piece at a time, so the corners are sharp
      const float wide = p.x[i + 1] - p.x[i];
      const int steps = (wide * w < 1.0f) ? 1 : 32;
      gfx_to(x + w * p.x[i],y + h * (1.0f - p.y[i]));
      for (int j=1; j<steps; j++) {
        const float at = p.x[i] + wide * (float)j / (float)steps;
        gfx_to(x + w * at,y + h * (1.0f - widget_points_find(&p,is_soft,at)));
      }
      gfx_to(x + w * p.x[i + 1],y + h * (1.0f - p.y[i + 1]));
    }
    if (part == 0) gfx_to(x + w,y + h);
    gfx_theme(gfx_accent,(part == 0) ? 0.2f : 1.0f);
    gfx_width((part == 2) ? 3.5f : 2.0f);
    if (part == 0) gfx_fill(); else gfx_stroke();
  }
  if (now >= 0.0f) {
    const float at_x = x + w * widget_limit(now), at_y = y + h * (1.0f - widget_points_find(&p,is_soft,now));
    gfx_theme(gfx_second,0.5f);
    gfx_width(1);
    gfx_line(at_x,y + h,at_x,at_y);
    gfx_line(x,at_y,at_x,at_y);
    gfx_theme(gfx_second,1.0f);
    gfx_disc(at_x,at_y,4);
  }
  for (int i=0; i<p.count; i++) widget_handle(gfx,x + w * p.x[i],y + h * (1.0f - p.y[i]),hot == i + 1);
}

// a point can be dragged, and the line between two of them up and down. in an empty place there will be a new point, and a double-click
// takes one away, or makes the line straight. with shift the points are on sixteenths

static inline int widget_curve_mouse(float* xs, float* ys, float* bends, float* count, int is_soft, float* keep, float mx, float my, float move_y, int begin, int down, int twice, int shift, float x, float y, float w, float h) {
  widget_points p = widget_curve_get(xs,ys,bends,*count);
  float px = widget_pad_x(mx,x,w), py = widget_pad_y(my,y,h);
  if (begin) {
    keep[0] = (float)widget_curve_at(xs,ys,bends,*count,is_soft,mx,my,x,y,w,h);
    if (keep[0] > 100.5f) keep[1] = p.bend[(int)keep[0] - 101];
    if ((keep[0] < 0.5f) && (p.count < WIDGET_CURVE)) {
      int after = 0;
      while ((after < p.count - 2) && (px > p.x[after + 1])) after++;
      for (int i=p.count; i>after+1; i--) { p.x[i] = p.x[i - 1]; p.y[i] = p.y[i - 1]; p.bend[i] = p.bend[i - 1]; }
      p.bend[after + 1] = 0.0f;
      p.count++;
      keep[0] = (float)(after + 2);
    }
    else if ((keep[0] > 0.5f) && !twice) return 0;
  }
  const int hot = (int)keep[0];
  if (!down || (hot < 1)) return 0;
  if (hot > 100) {
    const int i = hot - 101;
    if (i >= p.count - 1) return 0;
    if (twice) { p.bend[i] = 0.0f; keep[0] = 0.0f; }
    else {
      keep[1] += move_y * 0.008f * (shift ? 0.2f : 1.0f) * ((p.y[i + 1] >= p.y[i]) ? 1.0f : -1.0f);
      keep[1] = (keep[1] > -1.0f) ? ((keep[1] < 1.0f) ? keep[1] : 1.0f) : -1.0f;
      p.bend[i] = keep[1];
    }
  }
  else {
    const int i = hot - 1;
    const int is_end = (i == 0) || (i == p.count - 1);
    if (i >= p.count) return 0;
    if (twice) {
      keep[0] = 0.0f;
      if (is_end) return 0;
      p.count--;
      for (int j=i; j<p.count; j++) { p.x[j] = p.x[j + 1]; p.y[j] = p.y[j + 1]; p.bend[j] = p.bend[j + 1]; }
    }
    else {
      if (shift) { px = roundf(px * 16.0f) / 16.0f; py = roundf(py * 16.0f) / 16.0f; }
      p.y[i] = py;
      if (!is_end) p.x[i] = fminf(fmaxf(px,p.x[i - 1]),p.x[i + 1]);
    }
  }
  for (int i=0; i<p.count; i++) { xs[i] = p.x[i]; ys[i] = p.y[i]; bends[i] = p.bend[i]; }
  *count = (float)p.count;
  return 1;
}

//---------- a bar with two ends

static inline int widget_range_at(float from, float to, float mx, float x, float w) {
  const float left = x + w * from, right = x + w * to;
  const float near = fminf(6.0f,fmaxf((right - left) * 0.3f,2.0f));         // there must be a middle in a short one too
  if (fabsf(mx - right) < ((mx > right) ? 8.0f : near)) return 2;
  if (fabsf(mx - left) < ((mx < left) ? 8.0f : near)) return 1;
  if (mx < left) return 1;
  return (mx > right) ? 2 : 3;
}

static inline void widget_range_draw(const gfx_canvas* gfx, float from, float to, int hot, float x, float y, float w, float h) {
  const float left = x + w * from, wide = fmaxf(w * (to - from),2.0f), grip = fminf(4.0f,wide * 0.5f);
  gfx_theme(gfx_dim,0.25f);
  gfx_box(x,y,w,h,3);
  gfx_theme(gfx_accent,(hot == 3) ? 0.75f : 0.5f);
  gfx_box(left,y,wide,h,3);
  gfx_theme((hot == 1) ? gfx_bright : gfx_accent,1.0f);
  gfx_box(left,y,grip,h,2);
  gfx_theme((hot == 2) ? gfx_bright : gfx_accent,1.0f);
  gfx_box(left + wide - grip,y,grip,h,2);
}

// beside it: the nearest end jumps to the mouse. a double-click makes it as wide as it can be

static inline int widget_range_mouse(float* from, float* to, float* keep, float mx, float move_x, int begin, int down, int twice, int shift, float x, float w) {
  const float much = shift ? 0.2f : 1.0f;
  if (begin) {
    const float at = widget_limit((mx - x) / w);
    keep[0] = (float)widget_range_at(*from,*to,mx,x,w);
    if ((keep[0] == 1.0f) && (mx < x + w * *from - 8.0f)) *from = at;
    if ((keep[0] == 2.0f) && (mx > x + w * *to + 8.0f)) *to = at;
    keep[1] = *from;
    keep[2] = *to;
    return 1;
  }
  if (!down || (keep[0] < 0.5f)) return 0;
  if (twice) { *from = 0.0f; *to = 1.0f; keep[0] = 0.0f; return 1; }
  const float move = move_x / w * much;                     // keep goes on outside of the edges, so the mouse and the bar don't come apart
  if (keep[0] != 2.0f) keep[1] += move;
  if (keep[0] != 1.0f) keep[2] += move;
  if (keep[0] == 1.0f) *from = fminf(widget_limit(keep[1]),*to);
  if (keep[0] == 2.0f) *to = fmaxf(widget_limit(keep[2]),*from);
  if (keep[0] == 3.0f) {
    const float wide = keep[2] - keep[1];
    *from = fminf(fmaxf(keep[1],0.0f),1.0f - wide);
    *to = *from + wide;
  }
  return 1;
}

//---------- a row of numbers

static inline int widget_number_at(int count, float mx, float my, float x, float y, float w, float h) {
  return ((mx >= x) && (my >= y) && (mx < x + w) && (my < y + h)) ? (int)((mx - x) / w * (float)count) : -1;
}

static inline void widget_numbers(const gfx_canvas* gfx, int count, int shown, int is_over, float mx, float my, float x, float y, float w, float h) {
  const float wide = w / (float)count;
  const int at = is_over ? widget_number_at(count,mx,my,x,y,w,h) : -1;
  for (int i=0; i<count; i++) {
    gfx_theme((i == shown) ? gfx_accent : gfx_dim,(i == shown) ? 0.8f : (i == at) ? 0.5f : 0.25f);
    gfx_rect(x + wide * (float)i + 1.0f,y,wide - 2.0f,h);
    gfx_theme(gfx_bright,(i == shown) ? 1.0f : 0.7f);
    gfx_number(x + wide * ((float)i + 0.5f),y + h * 0.5f + 4.0f,11,0,(float)(i + 1),0);
  }
}
