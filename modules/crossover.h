// crossover: a sound in 1 to 8 parts, from low to high, and the picture to drag them in. for band_levels, band_compressor and band_split.
// write "uses gfx fft crossover" in a module. the parts are saved in lists, and all of these are used below:
//
//   values bands 1 = 0 min 0 max 8         how many there are. 0 is the three it begins with
//   values edges 7 = 0 min 0 max 1         where the lines are: 0 is 20 Hz, and 1 is 20000 Hz
//   values level 8 = 0 min -36 max 12      something for each of them, that is dragged up and down
//   values off 8 = 0 min 0 max 2           1 is mute, and 2 is solo
//
//   state:   crossover split;
//   init:    crossover_start(&s.split,sr);
//   block:   crossover_block(&s.split,edges,bands[0]);
//   sample:  float part[8];
//            crossover_next(&s.split);                         once for each sample. s.split.count is how many parts there are now
//            crossover_run(&s.split,0,left,part);              0 is the left side, and 1 the right
//            part[i] *= ...
//            left_out = crossover_sum(&s.split,0,part);        if nothing was changed, it is as loud as before everywhere
//            left_out *= s.split.fade;                         a short silence, so it doesn't click when there are more parts, or fewer
//
//   or crossover_align(&s.split,0,part) instead of crossover_sum, to send the parts out alone. they can be added together somewhere else
//   crossover_is_on(off,s.split.count,i) is 0 when a part is muted, or another one is solo
//
//   the picture. low and high are the ends of what is dragged (as in the list), and hot is what the mouse is over
//     gfx:   hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? crossover_at(edges,bands[0],mouse_x,mouse_y,x,y,w,h) : 0;
//            crossover_draw(gfx,edges,bands[0],level,low,high,"dB",off,hot,x,y,w,h);
//     mouse: crossover_mouse(8,edges,&count,level,low,high,usual,0,0,off,mouse_keep,mouse_x,mouse_y,mouse_move_x,mouse_move_y,mouse_wheel,
//                            mouse_begin,mouse_down,mouse_twice,mouse_shift,mouse_ctrl,x,y,w,h);
//            8 is the most parts there can be, and count is bands[0] in a float of its own. usual is what a double-click on a level gives. the two 0 can be another list, and
//            how far it goes to both sides of 0: the wheel changes it, and so does ctrl
//
//   the sound behind it, what comes in (dim) and what goes out
//     state:   crossover_past past;
//     sample:  crossover_add(&s.past,in,out);
//     gfx:     crossover_draw_sound(gfx,&s.past,sr,x,y,w,h);

#define CROSSOVER_BANDS 8
#define CROSSOVER_NEAR  0.05f         // two lines can't be closer than this

//---------- where the lines are

typedef struct { int count; float edge[CROSSOVER_BANDS + 1]; } crossover_places;       // edge[i] and edge[i + 1] are the two sides of part i

static inline crossover_places crossover_get(const float* edges, float bands) {
  crossover_places p;
  p.count = (int)(bands + 0.5f);
  if (p.count > CROSSOVER_BANDS) p.count = CROSSOVER_BANDS;
  const int is_new = (p.count < 1);
  if (is_new) p.count = 3;
  p.edge[0] = 0.0f;
  for (int i=1; i<p.count; i++) {
    p.edge[i] = is_new ? ((i == 1) ? 0.333f : 0.7f) : edges[i - 1];                    // 200 and 2500 Hz
    if (p.edge[i] < p.edge[i - 1]) p.edge[i] = p.edge[i - 1];
  }
  p.edge[p.count] = 1.0f;
  return p;
}

static inline float crossover_freq(float place) { return 20.0f * powf(1000.0f,place); }

static inline int crossover_is_on(const float* off, int count, int i) {
  for (int j=0; j<count; j++) if (off[j] > 1.5f) return off[i] > 1.5f;
  return off[i] < 0.5f;
}

//---------- the sound. linkwitz-riley, 24 dB per octave

typedef struct {
  int   count;
  float edge[CROSSOVER_BANDS - 1];                  // follows the lines in about 20 ms
  float want[CROSSOVER_BANDS - 1];
  float g[CROSSOVER_BANDS - 1];
  float a[CROSSOVER_BANDS - 1];
  float low[2][CROSSOVER_BANDS - 1][2][2];          // side, line, and two filters after each other
  float late[2][CROSSOVER_BANDS - 1][CROSSOVER_BANDS][2];     // the parts below a line go through one there too, so they are as late as the rest
  float fade;
  float step;
  float glide;
  float sr;
  int   want_count;
  int   tick;
} crossover;

static inline void crossover_start(crossover* c, float sr) {
  c->sr = sr;
  c->step = 1.0f / (0.004f * sr);
  c->glide = 1.0f - expf(-16.0f / (0.02f * sr));
}

static inline void crossover_make(crossover* c) {
  for (int i=0; i<c->count-1; i++) {
    float hz = crossover_freq(c->edge[i]);
    if (hz > 0.45f * c->sr) hz = 0.45f * c->sr;
    c->g[i] = tanf(3.14159265f * hz / c->sr);
    c->a[i] = 1.0f / (1.0f + c->g[i] * (c->g[i] + 1.41421356f));
  }
}

static inline void crossover_block(crossover* c, const float* edges, float bands) {
  const crossover_places p = crossover_get(edges,bands);
  c->want_count = p.count;
  for (int i=1; i<p.count; i++) c->want[i - 1] = p.edge[i];
}

static inline void crossover_next(crossover* c) {
  if (c->count != c->want_count) {                  // first it gets silent, and then it is another number of parts
    c->fade -= c->step;
    if (c->fade > 0.0f) return;
    c->count = c->want_count;
    memcpy(c->edge,c->want,sizeof(c->edge));
    memset(c->low,0,sizeof(c->low));
    memset(c->late,0,sizeof(c->late));
    c->fade = 0.0f;
    crossover_make(c);
  }
  else if (c->fade < 1.0f) c->fade = fminf(c->fade + c->step,1.0f);
  if (++c->tick < 16) return;
  c->tick = 0;
  int moves = 0;
  for (int i=0; i<c->count-1; i++) {
    const float away = c->want[i] - c->edge[i];
    if (away == 0.0f) continue;
    c->edge[i] = (fabsf(away) < 1e-5f) ? c->want[i] : c->edge[i] + c->glide * away;
    moves = 1;
  }
  if (moves) crossover_make(c);
}

// one filter with 12 dB per octave. all is everything that came in, as late as the low and the high part added together

static inline float crossover_filter(const crossover* c, int i, float* z, float in, float* all) {
  const float band = c->a[i] * (z[0] + c->g[i] * (in - z[1]));
  const float low = z[1] + c->g[i] * band;
  z[0] = 2.0f * band - z[0];
  z[1] = 2.0f * low - z[1];
  *all = in - 2.82842712f * band;
  return low;
}

static inline void crossover_run(crossover* c, int side, float in, float* part) {
  for (int i=0; i<c->count-1; i++) {
    float all, unused;
    const float low = crossover_filter(c,i,c->low[side][i][0],in,&all);
    part[i] = crossover_filter(c,i,c->low[side][i][1],low,&unused);
    in = all - part[i];
  }
  if (c->count > 0) part[c->count - 1] = in;
}

static inline float crossover_sum(crossover* c, int side, const float* part) {
  if (c->count < 1) return 0.0f;
  float sum = part[0];
  for (int i=1; i<c->count; i++) {
    if (i < c->count - 1) crossover_filter(c,i,c->late[side][i][0],sum,&sum);
    sum += part[i];
  }
  return sum;
}

static inline void crossover_align(crossover* c, int side, float* part) {
  for (int i=1; i<c->count-1; i++) for (int j=0; j<i; j++) crossover_filter(c,i,c->late[side][i][j],part[j],&part[j]);
}

//---------- the sound behind the picture

typedef struct { float in[4096], out[4096]; uint32_t pos; } crossover_past;

static inline void crossover_add(crossover_past* past, float in, float out) {
  past->in[past->pos & 4095u] = in;
  past->out[past->pos & 4095u] = out;
  past->pos += 1u;
}

static inline void crossover_draw_sound(const gfx_canvas* gfx, const crossover_past* past, float sr, float x, float y, float w, float h) {
  float re[2048], im[2048], loud[1024];
  const uint32_t start = past->pos - 2048u;
  for (int which=0; which<2; which++) {
    const float* list = which ? past->out : past->in;
    for (int i=0; i<2048; i++) { re[i] = list[(start + (uint32_t)i) & 4095u] * fft_window(i,2048); im[i] = 0.0f; }
    fft(re,im,2048);
    for (int i=0; i<1024; i++) loud[i] = re[i] * re[i] + im[i] * im[i];
    gfx_begin();
    gfx_move(x,y + h);
    for (int i=0; i<=(int)w; i+=2) {                // the loudest between this point and the next. 3 dB higher for each octave up, so music is about flat
      const float hz = crossover_freq((float)i / w), from = hz * 2048.0f / sr, until = crossover_freq((float)(i + 2) / w) * 2048.0f / sr;
      const int first = (int)from;
      float most = 0.0f;
      if (first < 1023) most = gfx_mix(loud[first],loud[first + 1],from - (float)first);
      for (int j=first+1; (j <= (int)until) && (j < 1024); j++) most = fmaxf(most,loud[j]);
      const float db = 10.0f * log10f(most / (512.0f * 512.0f) * hz * 0.001f + 1e-12f);
      gfx_to(x + (float)i,y + h * (1.0f - gfx_part(db,-84.0f,6.0f)));
    }
    gfx_to(x + w,y + h);
    if (which) gfx_theme(gfx_accent,0.35f);
    else gfx_theme(gfx_dim,0.3f);
    gfx_fill();
  }
}

//---------- the picture

/*
  what is under the mouse: 1 to 7 is a line, 11 to 18 the level of a part (anywhere in it), 21 and up is mute, 31 solo and 41 the x that takes
  it away. 0 is nothing
*/

// one of the three small buttons of a part: beside each other when there is room, else above each other. returns 0 if there is no room at all

static inline int crossover_button(const crossover_places* p, int i, int which, float x, float y, float w, float h, float* bx, float* by) {
  const float left = x + w * p->edge[i], wide = w * (p->edge[i + 1] - p->edge[i]), middle = left + wide * 0.5f;
  if ((wide < 18.0f) || (h < 90.0f)) return 0;
  const int buttons = (p->count > 1) ? 3 : 2;
  const int is_row = (wide >= 56.0f);
  *bx = is_row ? middle + ((float)which - 0.5f * (float)buttons) * 17.0f + 1.0f : middle - 7.5f;
  *by = y + h - (is_row ? 19.0f : 19.0f + 17.0f * (float)(buttons - 1 - which));
  return which < buttons;
}

static inline int crossover_at(const float* edges, float bands, float mx, float my, float x, float y, float w, float h) {
  const crossover_places p = crossover_get(edges,bands);
  float bx, by, best = 6.0f;
  int at = 0;
  if ((mx < x - 4.0f) || (mx > x + w + 4.0f) || (my < y - 4.0f) || (my > y + h + 4.0f)) return 0;
  for (int i=0; i<p.count; i++) {
    for (int j=0; j<3; j++) if (crossover_button(&p,i,j,x,y,w,h,&bx,&by) && gfx_inside(mx,my,bx - 1.0f,by - 1.0f,17.0f,17.0f)) return 21 + 10 * j + i;
  }
  for (int i=1; i<p.count; i++) {
    const float away = fabsf(mx - x - w * p.edge[i]);
    if (away < best) { best = away; at = i; }
  }
  if (at) return at;
  for (int i=0; i<p.count; i++) if (mx < x + w * p.edge[i + 1]) return 11 + i;
  return 10 + p.count;
}

static inline float crossover_y(float value, float low, float high, float y, float h) { return y + h * (1.0f - gfx_part(value,low,high)); }

static inline void crossover_text(const gfx_canvas* gfx, float x, float y, float left, float right, const char* text) {      /* in the middle of x, but between left and right */
  const float wide = gfx_text_width(11.0f,text) + 8.0f;
  x = gfx_limit(x - wide * 0.5f,left + 1.0f,right - wide - 1.0f);
  gfx_theme(gfx_back,0.85f);
  gfx_rect(x,y - 9.0f,wide,17.0f);
  gfx_theme(gfx_bright,1.0f);
  gfx_text(x + 4.0f,y + 4.0f,11.0f,-1,text);
}

static inline void crossover_draw(const gfx_canvas* gfx, const float* edges, float bands, const float* level, float low, float high, const char* unit, const float* off,
                                  int hot, float x, float y, float w, float h) {
  static const char* const names[3] = { "M", "S", "x" };
  const crossover_places p = crossover_get(edges,bands);
  char text[48];
  float bx, by;
  for (int i=0; i<p.count; i++) {
    const float left = x + w * p.edge[i], right = x + w * p.edge[i + 1], at = crossover_y(level[i],low,high,y,h);
    const int is_on = crossover_is_on(off,p.count,i), is_here = (hot % 10 == i + 1) && (hot > 10);
    if (!is_on) { gfx_theme(gfx_back,0.65f); gfx_rect(left,y,right - left,h); }
    if (hot == 11 + i) { gfx_theme(gfx_bright,0.05f); gfx_rect(left,y,right - left,h); }
    gfx_theme(is_on ? gfx_second : gfx_dim,(hot == 11 + i) ? 1.0f : 0.8f);
    gfx_width((hot == 11 + i) ? 3.0f : 2.0f);
    gfx_line(left + 2.0f,at,right - 2.0f,at);
    for (int j=0; j<3; j++) {
      if (!crossover_button(&p,i,j,x,y,w,h,&bx,&by)) continue;
      const int is_down = ((j == 0) && (off[i] > 0.5f) && (off[i] < 1.5f)) || ((j == 1) && (off[i] > 1.5f));
      const int is_hot = (hot == 21 + 10 * j + i);
      if (!is_down && !is_here && (j == 2)) continue;                     // the x is only there when it is needed
      if (is_down) gfx_theme(j ? gfx_accent : gfx_second,1.0f);
      else gfx_theme(gfx_dim,is_hot ? 0.5f : 0.25f);
      gfx_draw_box(gfx,bx,by,15,15,3,0);
      if (is_down) gfx_theme(gfx_back,1.0f);
      else gfx_theme(gfx_bright,is_hot ? 1.0f : 0.6f);
      gfx_text(bx + 7.5f,by + 11.0f,10,0,names[j]);
    }
  }
  for (int i=1; i<p.count; i++) {
    const float at = x + w * p.edge[i];
    gfx_theme(gfx_bright,(hot == i) ? 1.0f : 0.55f);
    gfx_width((hot == i) ? 2.0f : 1.0f);
    gfx_line(at,y,at,y + h);
    gfx_draw_triangle(gfx,at - 5.0f,y,at + 5.0f,y,at,y + 7.0f);
  }
  if ((hot > 0) && (hot < p.count)) {
    const float hz = crossover_freq(p.edge[hot]);
    snprintf(text,sizeof(text),(hz < 1000.0f) ? "%.0f Hz" : "%.2f kHz",(hz < 1000.0f) ? hz : hz * 0.001f);
    crossover_text(gfx,x + w * p.edge[hot],y + 18.0f,x,x + w,text);
  }
  if ((hot > 10) && (hot <= 10 + p.count)) {
    const int i = hot - 11;
    const float at = crossover_y(level[i],low,high,y,h);
    snprintf(text,sizeof(text),"%.1f %s",level[i],unit);
    crossover_text(gfx,x + w * 0.5f * (p.edge[i] + p.edge[i + 1]),(at > y + 24.0f) ? at - 13.0f : at + 13.0f,x,x + w,text);
  }
}

// takes line i away, and what is between it and the next one. keeps is the part whose level stays

static inline void crossover_join(crossover_places* p, float* level, float* other, float* off, int line, int keeps) {
  const int gone = (keeps == line) ? line - 1 : line;
  for (int i=line; i<p->count; i++) p->edge[i] = p->edge[i + 1];
  for (int i=gone; i<p->count-1; i++) {
    level[i] = level[i + 1];
    off[i] = off[i + 1];
    if (other) other[i] = other[i + 1];
  }
  p->count -= 1;
}

// returns 1 when something was changed. keep[0] is what is dragged, and keep[1] where it would be without any limits

static inline int crossover_mouse(int most, float* edges, float* bands, float* level, float low, float high, float usual, float* other, float other_most, float* off, float* keep,
                                  float mx, float my, float move_x, float move_y, float wheel, int begin, int down, int twice, int shift, int ctrl, float x, float y, float w, float h) {
  crossover_places p = crossover_get(edges,*bands);
  const float much = shift ? 0.2f : 1.0f;
  if (wheel != 0.0f) {                              // over a part
    const int part = crossover_at(edges,*bands,mx,my,x,y,w,h) - 11;
    if ((part < 0) || (part >= p.count)) return 0;
    if (other) other[part] = gfx_limit(other[part] + wheel * 0.5f * much,-other_most,other_most);
    else level[part] = gfx_limit(level[part] + wheel * (high - low) / 96.0f * much,low,high);
    return 1;
  }
  if (begin) keep[0] = (float)crossover_at(edges,*bands,mx,my,x,y,w,h);
  const int hot = (int)keep[0], what = hot / 10, i = hot % 10 - 1;
  if (!hot || !down) return 0;
  if (what == 0) {                                  // a line. hot is its number
    if (hot >= p.count) return 0;
    if (twice) { crossover_join(&p,level,other,off,hot,hot - 1); keep[0] = 0.0f; }
    else if (begin) keep[1] = p.edge[hot];
    else {
      keep[1] += move_x / w * much;
      p.edge[hot] = gfx_limit(keep[1],p.edge[hot - 1] + CROSSOVER_NEAR,p.edge[hot + 1] - CROSSOVER_NEAR);
    }
  }
  else if (i >= p.count) return 0;
  else if (what == 1) {
    if (twice) {
      keep[0] = 0.0f;
      if (fabsf(my - crossover_y(level[i],low,high,y,h)) < 9.0f) { level[i] = usual; if (other) other[i] = 0.0f; }
      else {                                        // a new line here. both sides are as this part was
        const float place = (mx - x) / w;
        if ((p.count >= most) || (place < p.edge[i] + CROSSOVER_NEAR) || (place > p.edge[i + 1] - CROSSOVER_NEAR)) return 0;
        for (int j=p.count; j>i; j--) {
          p.edge[j + 1] = p.edge[j];
          level[j] = level[j - 1];
          off[j] = off[j - 1];
          if (other) other[j] = other[j - 1];
        }
        p.edge[i + 1] = place;
        p.count += 1;
      }
    }
    else if (begin) { keep[1] = (ctrl && other) ? other[i] : level[i]; keep[2] = (float)(ctrl && other); }
    else if (keep[2] > 0.5f) other[i] = gfx_limit(keep[1] -= move_y * 0.1f * much,-other_most,other_most);
    else {
      level[i] = gfx_limit(keep[1] -= move_y * (high - low) / h * much,low,high);
      if (!shift && (fabsf(level[i] - usual) < (high - low) * 0.01f)) level[i] = usual;       // it is easy to find again
    }
  }
  else if (!begin) return 0;
  else if (what == 2) off[i] = ((off[i] > 0.5f) && (off[i] < 1.5f)) ? 0.0f : 1.0f;
  else if (what == 3) off[i] = (off[i] > 1.5f) ? 0.0f : 2.0f;
  else if (p.count > 1) {
    crossover_join(&p,level,other,off,(i > 0) ? i : 1,(i > 0) ? i - 1 : 1);
    keep[0] = 0.0f;
  }
  for (int j=1; j<p.count; j++) edges[j - 1] = p.edge[j];
  *bands = (float)p.count;
  return 1;
}
