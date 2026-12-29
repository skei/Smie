// timeline: lanes with blocks of any length that you draw, in time with the song. for timeline and lanes, and for your own.
// write "uses timeline" in a module, and:
//
//   values block 640 = 0 min 0 max 1        64 for each lane
//   values mute 10 = 0 min 0 max 1          one for each lane
//   state:    timeline_place place[10];     what each lane does now
//             int step;
//   block:    timeline_look(s.place,10,block,mute,s.step,(int)steps);                  if something was drawn
//   sample:   timeline_next(s.place,10,block,mute,&s.step,place,(int)steps,per);       place: where the song is, in steps. below 0 is nowhere
//             s.place[i].on, .amount, .count and .length                               count and length are in samples
//   gfx:      hot = timeline_draw(gfx,block,mute,10,names,amounts,(int)steps,per_beat,s.now,mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
//   mouse:    timeline_mouse(block,mute,10,amounts,(int)steps,mouse_keep,...);         see lanes.mod
//
// with several patterns, each is a list of its own (block, block2 ...). a row of numbers below the lanes chooses one, and one that is
// dragged to another is copied there. see lanes.mod for all of it:
//   sample:   which = timeline_which(song_beat / beats,(int)steps,pattern,chain);      0 is the first. timeline_forget() when it is another one
//   gfx:      timeline_numbers(gfx,patterns,64 * lanes,shown,which,chain,...);
//   mouse:    n = timeline_click(patterns,64 * lanes,mouse_keep,...);                  the number that was clicked, or 0
//
// a block is 0.1 to 1 in its first step, which is also how much (0 to 1), and TIMELINE_ON in the others. 0 is nothing.
// amounts[] is how much a new block has. below 0: this lane has no amount

#define TIMELINE_STEPS 64
#define TIMELINE_ON    0.02f
#define TIMELINE_NAMES 52.0f          // how wide the names are
#define TIMELINE_PATTERNS 8
#define TIMELINE_NUMBERS 18.0f        // how high the row with their numbers is

typedef struct {
  int    on;                          // 1 inside of a block
  int    begin, end;                  // the steps of it
  float  amount;                      // 0 to 1
  double count;                       // samples since it began
  double length;
} timeline_place;

static inline int   timeline_is_begin(float value)      { return value > 0.06f; }
static inline float timeline_amount(float value)        { return fminf(fmaxf((value - 0.1f) / 0.9f,0.0f),1.0f); }
static inline float timeline_value(float amount)        { return 0.1f + 0.9f * fminf(fmaxf(amount,0.0f),1.0f); }

// where the block at this step begins, or -1

static inline int timeline_begin(const float* row, int step) {
  if ((step < 0) || (step >= TIMELINE_STEPS)) return -1;
  while ((step >= 0) && (row[step] > 0.0f) && !timeline_is_begin(row[step])) step--;
  return ((step >= 0) && (row[step] > 0.0f)) ? step : -1;
}

// the first step after the block that begins here

static inline int timeline_end(const float* row, int begin, int steps) {
  int end = begin + 1;
  while ((end < steps) && (row[end] > 0.0f) && !timeline_is_begin(row[end])) end++;
  return end;
}

static inline void timeline_look(timeline_place* places, int lanes, const float* block, const float* mute, int step, int steps) {
  for (int i=0; i<lanes; i++) {
    const float* row = block + i * TIMELINE_STEPS;
    const int begin = ((step < 0) || (mute[i] > 0.5f)) ? -1 : timeline_begin(row,step);
    timeline_place* p = &places[i];
    if (begin != p->begin) p->on = 0;                       // it begins, or ends
    p->begin = begin;
    if (begin < 0) continue;
    p->end = timeline_end(row,begin,steps);
    p->amount = timeline_amount(row[begin]);
  }
}

static inline void timeline_next(timeline_place* places, int lanes, const float* block, const float* mute, int* step, double place, int steps, double per) {
  const int now = (place < 0.0) ? -1 : ((int)place < steps) ? (int)place : steps - 1;
  if (now != *step) {
    if (now < *step) for (int i=0; i<lanes; i++) { places[i].on = 0; places[i].begin = -1; }      // around again, or the song has jumped
    *step = now;
    timeline_look(places,lanes,block,mute,now,steps);
  }
  for (int i=0; i<lanes; i++) {
    timeline_place* p = &places[i];
    if (p->begin < 0) { p->on = 0; continue; }
    if (p->on) p->count += 1.0;
    else { p->on = 1; p->count = (place - (double)p->begin) * per; if (p->count < 1.5) p->count = 0.0; }
    p->length = (double)(p->end - p->begin) * per;
  }
}

// what is under the mouse: the lane, the step (-1 is the name of the lane), the block, and if it is the right end of it

typedef struct {
  int lane, step, begin, end, is_edge;
} timeline_spot;

static inline timeline_spot timeline_find(const float* block, int lanes, int steps, float x, float y, float w, float h) {
  timeline_spot spot = { -1, -1, -1, -1, 0 };
  const float wide = (w - TIMELINE_NAMES) / (float)steps, high = h / (float)lanes;
  if ((x < 0.0f) || (y < 0.0f) || (x >= w) || (y >= h)) return spot;
  spot.lane = (int)(y / high);
  if (spot.lane >= lanes) spot.lane = lanes - 1;
  if (x < TIMELINE_NAMES) return spot;
  spot.step = (int)((x - TIMELINE_NAMES) / wide);
  if (spot.step >= steps) spot.step = steps - 1;
  spot.begin = timeline_begin(block + spot.lane * TIMELINE_STEPS,spot.step);
  if (spot.begin < 0) return spot;
  spot.end = timeline_end(block + spot.lane * TIMELINE_STEPS,spot.begin,steps);
  spot.is_edge = (TIMELINE_NAMES + wide * (float)spot.end - x) < fminf(7.0f,wide * 0.4f);
  return spot;
}

// the lanes, with the first at the top. it gives back what is under the mouse, or is dragged

static inline timeline_spot timeline_draw(const gfx_canvas* gfx, const float* block, const float* mute, int lanes, const char* const* names, const float* amounts,
  int steps, float per_beat, float now, int over, int down, float mx, float my, const float* keep, float w, float h) {
  const float wide = (w - TIMELINE_NAMES) / (float)steps, high = h / (float)lanes;
  timeline_spot hot = { -1, -1, -1, -1, 0 };
  int is_empty = 1;
  if (down && (keep[0] >= 1.0f)) {
    hot.lane = (int)keep[1];
    hot.begin = timeline_begin(block + hot.lane * TIMELINE_STEPS,(int)keep[2]);
    hot.step = hot.begin;
    hot.is_edge = (keep[0] == 1.0f);
    if (hot.begin >= 0) hot.end = timeline_end(block + hot.lane * TIMELINE_STEPS,hot.begin,steps);
  }
  else if (over && !down) hot = timeline_find(block,lanes,steps,mx,my,w,h);
  gfx_theme(gfx_back,1.0f);
  gfx_rect(0,0,w,h);
  for (int i=0; i<lanes; i++) {
    gfx_theme(gfx_dim,(i & 1) ? 0.1f : 0.18f);
    gfx_rect(TIMELINE_NAMES,high * (float)i,w - TIMELINE_NAMES,high);
  }
  gfx_width(1);
  for (int i=0; i<steps; i++) {
    const float beat = (float)i / per_beat;
    const int is_beat = fabsf(beat - roundf(beat)) < 0.01f, is_bar = is_beat && ((int)roundf(beat) % 4 == 0);
    if (!is_beat && (wide < 5.0f)) continue;
    gfx_theme(gfx_dim,is_bar ? 0.8f : is_beat ? 0.4f : 0.15f);
    gfx_line(TIMELINE_NAMES + wide * (float)i,0,TIMELINE_NAMES + wide * (float)i,h);
  }
  for (int i=0; i<lanes; i++) {
    const float* row = block + i * TIMELINE_STEPS;
    const float y = high * (float)i, light = (mute[i] > 0.5f) ? 0.25f : 1.0f;
    gfx_theme(gfx_bright,light * ((hot.lane == i) ? 1.0f : 0.65f));
    gfx_text(TIMELINE_NAMES - 6.0f,y + high * 0.5f + 4.0f,11,1,names[i]);
    for (int j=0; j<steps; j++) {
      if (!timeline_is_begin(row[j])) continue;
      const int end = timeline_end(row,j,steps);
      const float x = TIMELINE_NAMES + wide * (float)j + 1.0f, size = wide * (float)(end - j) - 2.0f;
      const int is_now = (now >= (float)j) && (now < (float)end), is_hot = (hot.lane == i) && (hot.begin == j);
      const float part = (amounts[i] < 0.0f) ? 1.0f : 0.15f + 0.85f * timeline_amount(row[j]);
      is_empty = 0;
      gfx_theme(is_now ? gfx_second : gfx_accent,0.4f * light);
      gfx_rect(x,y + 1.0f,size,high - 2.0f);
      gfx_theme(is_now ? gfx_second : gfx_accent,light);
      gfx_rect(x,y + 1.0f + (high - 2.0f) * (1.0f - part),size,(high - 2.0f) * part);
      if (is_hot) {
        gfx_theme(gfx_bright,1.0f);
        gfx_frame(x,y + 1.5f,size,high - 3.0f);
        if (hot.is_edge) gfx_rect(x + size - 3.0f,y + 1.0f,3.0f,high - 2.0f);
      }
    }
  }
  if ((hot.step >= 0) && (hot.begin < 0)) {                 // here a new block would begin
    gfx_theme(gfx_bright,0.5f);
    gfx_frame(TIMELINE_NAMES + wide * (float)hot.step + 1.0f,high * (float)hot.lane + 1.5f,wide - 2.0f,high - 3.0f);
  }
  if (is_empty) {
    gfx_theme(gfx_bright,0.7f);
    gfx_text(TIMELINE_NAMES + (w - TIMELINE_NAMES) * 0.5f,h * 0.5f,13,0,"draw blocks here");
  }
  if (now >= 0.0f) {
    gfx_theme(gfx_bright,0.9f);
    gfx_line(TIMELINE_NAMES + wide * now,0,TIMELINE_NAMES + wide * now,h);
  }
  return hot;
}

static inline void timeline_put(float* row, int begin, int end, float value) {
  row[begin] = value;
  for (int i=begin+1; i<end; i++) row[i] = TIMELINE_ON;
  while ((end < TIMELINE_STEPS) && (row[end] > 0.0f) && !timeline_is_begin(row[end])) row[end++] = 0.0f;       // what was left of a longer one
}

// how far there is room to the left and right of these steps

static inline void timeline_space(const float* row, int steps, int begin, int end, int* first, int* last) {
  while ((begin > 0) && (row[begin - 1] <= 0.0f)) begin--;
  while ((end < steps) && (row[end] <= 0.0f)) end++;
  *first = begin;
  *last = end;
}

// keep: what it does (1 the right end, or a new one. 2 a block, and it isn't known yet if it is moved or gets another amount. 3 moves it.
// 4 the amount), the lane, where the block begins, where it was held, how long it is, the amount, if it is new, and where it began

static inline void timeline_mouse(float* block, float* mute, int lanes, const float* amounts, int steps, float* keep, float x, float y, float start_x, float start_y,
  float move_y, float wheel, int begin, int down, int twice, int slow, float w, float h) {
  const float wide = (w - TIMELINE_NAMES) / (float)steps;
  if (begin || (wheel != 0.0f)) {
    const timeline_spot spot = timeline_find(block,lanes,steps,x,y,w,h);
    if (spot.lane < 0) { keep[0] = 0.0f; return; }
    float* row = block + spot.lane * TIMELINE_STEPS;
    if (wheel != 0.0f) {
      if ((spot.begin >= 0) && (amounts[spot.lane] >= 0.0f)) row[spot.begin] = timeline_value(timeline_amount(row[spot.begin]) + wheel * 0.05f);
      return;
    }
    if (spot.step < 0) { mute[spot.lane] = (mute[spot.lane] > 0.5f) ? 0.0f : 1.0f; return; }
    keep[0] = ((spot.begin < 0) || spot.is_edge) ? 1.0f : 2.0f;
    keep[1] = (float)spot.lane;
    keep[2] = (float)((spot.begin < 0) ? spot.step : spot.begin);
    keep[3] = (float)spot.step;
    if (spot.begin < 0) timeline_put(row,spot.step,spot.step + 1,timeline_value(amounts[spot.lane]));
    keep[4] = (float)((spot.begin < 0) ? 1 : spot.end - spot.begin);
    keep[5] = timeline_amount(row[(int)keep[2]]);
    keep[6] = (spot.begin < 0) ? 1.0f : 0.0f;               // a new one
    keep[7] = keep[2];
    return;
  }
  if (!down || (keep[0] < 1.0f)) return;
  float* row = block + (int)keep[1] * TIMELINE_STEPS;
  const int from = (int)keep[2], long_now = timeline_end(row,from,steps) - from, step = (int)floorf((x - TIMELINE_NAMES) / wide);
  int first, last;
  if (twice) {                                              // a double-click takes it away
    for (int i=from; i<from+long_now; i++) row[i] = 0.0f;
    keep[0] = 0.0f;
    return;
  }
  if (keep[0] == 2.0f) {
    if (fabsf(x - start_x) > 4.0f) keep[0] = 3.0f;
    else if ((fabsf(y - start_y) > 4.0f) && (amounts[(int)keep[1]] >= 0.0f)) keep[0] = 4.0f;
  }
  timeline_space(row,steps,from,from + long_now,&first,&last);
  if (keep[0] == 1.0f) {                                    // longer, or shorter
    const int held = (int)keep[3];
    int begin_at = from, end_at = step + 1;
    if (keep[6] > 0.5f) {                                   // a new one can be drawn to the left too
      begin_at = (step < held) ? step : held;
      end_at = (step < held) ? held + 1 : step + 1;
    }
    if (begin_at < first) begin_at = first;
    if (end_at > last) end_at = last;
    if (end_at <= begin_at) end_at = begin_at + 1;
    const float value = row[from];
    for (int i=from; i<from+long_now; i++) row[i] = 0.0f;
    timeline_put(row,begin_at,end_at,value);
    keep[2] = (float)begin_at;
  }
  if (keep[0] == 3.0f) {                                    // to another place. it jumps over others when there is room behind them
    const int size = (int)keep[4];
    const int want = (int)fminf(fmaxf(roundf((x - start_x) / wide) + keep[7],0.0f),(float)(steps - size));
    const float value = row[from];
    int is_free = 1;
    for (int i=0; i<size; i++) if ((row[want + i] > 0.0f) && ((want + i < from) || (want + i >= from + long_now))) is_free = 0;
    if (is_free) {
      for (int i=from; i<from+long_now; i++) row[i] = 0.0f;
      timeline_put(row,want,want + size,value);
      keep[2] = (float)want;
    }
  }
  if (keep[0] == 4.0f) {
    keep[5] -= move_y * 0.01f * (slow ? 0.2f : 1.0f);
    row[from] = timeline_value(keep[5]);
  }
}

//---------- several patterns

// the one to play now, from 0. chain: how many are played one after the other, from this one

static inline int timeline_which(double place, int steps, float pattern, float chain) {
  const double count = floor((double)chain + 0.5), turn = floor(place / (double)steps);
  const int first = (int)(pattern + 0.5f) - 1;
  return (first + (int)(turn - floor(turn / count) * count)) & (TIMELINE_PATTERNS - 1);
}

// before another one is played

static inline void timeline_forget(timeline_place* places, int lanes, int* step) {
  for (int i=0; i<lanes; i++) { places[i].on = 0; places[i].begin = -1; }
  *step = -1;
}

// the lanes are above this. a very small picture has no numbers

static inline float timeline_lanes_h(float h) { return (h > 90.0f) ? h - TIMELINE_NUMBERS : h; }

// the one in the picture, from 0. with a chain it is the one that is played, until you have clicked on another one

static inline int timeline_shown(int which, float pattern, float chain, float look) {
  if (chain < 1.5f) return ((int)(pattern + 0.5f) - 1) & (TIMELINE_PATTERNS - 1);
  return (look > 0.5f) ? (int)(look + 0.5f) - 1 : which;
}

static inline float timeline_number_w(float w) { return fminf((w - TIMELINE_NAMES) / (float)TIMELINE_PATTERNS,34.0f); }

static inline int timeline_number_at(float x, float y, float w, float h) {
  const float place = (x - TIMELINE_NAMES) / timeline_number_w(w);
  return ((y >= timeline_lanes_h(h)) && (y < h) && (place >= 0.0f) && (place < (float)TIMELINE_PATTERNS)) ? (int)place : -1;
}

static inline void timeline_numbers(const gfx_canvas* gfx, const float* const* patterns, int size, int shown, int which, float pattern, float chain, float look, int over, int down,
  float mx, float my, const float* keep, float w, float h) {
  static const char* const names[TIMELINE_PATTERNS] = { "1", "2", "3", "4", "5", "6", "7", "8" };
  const float y = timeline_lanes_h(h) + 2.0f, wide = timeline_number_w(w), high = h - y;
  const int first = (int)(pattern + 0.5f) - 1, count = (int)(chain + 0.5f);
  const int dragged = (down && (keep[0] == 10.0f)) ? (int)keep[1] : -1, at = over ? timeline_number_at(mx,my,w,h) : -1;
  if (h - timeline_lanes_h(h) < 1.0f) return;
  gfx_theme(gfx_bright,0.65f);
  gfx_text(TIMELINE_NAMES - 6.0f,y + high * 0.5f + 4.0f,11,1,"Pattern");
  for (int i=0; i<TIMELINE_PATTERNS; i++) {
    const float x = TIMELINE_NAMES + wide * (float)i;
    int is_used = 0;
    for (int j=0; j<size; j++) if (patterns[i][j] > 0.0f) { is_used = 1; break; }
    gfx_theme((i == which) ? gfx_second : gfx_accent,(i == which) ? 0.8f : is_used ? 0.45f : 0.12f);
    gfx_rect(x + 1.0f,y,wide - 2.0f,high);
    if ((count > 1) && (((i - first) & (TIMELINE_PATTERNS - 1)) < count)) {          // it is in the chain
      gfx_theme(gfx_second,1.0f);
      gfx_rect(x + 1.0f,y + high - 2.0f,wide - 2.0f,2.0f);
    }
    if ((i == shown) || (i == dragged) || ((i == at) && (!down || (dragged >= 0)))) {
      gfx_theme(gfx_bright,(i == shown) ? 1.0f : 0.6f);
      gfx_width(1);
      gfx_frame(x + 1.5f,y + 0.5f,wide - 3.0f,high - 1.0f);
    }
    gfx_theme(gfx_bright,((i == shown) || is_used) ? 1.0f : 0.5f);
    gfx_text(x + wide * 0.5f,y + high * 0.5f + 4.0f,11,0,names[i]);
  }
  gfx_theme(gfx_bright,0.65f);
  if ((dragged >= 0) && (at >= 0) && (at != dragged)) gfx_text(TIMELINE_NAMES + wide * 8.0f + 8.0f,y + high * 0.5f + 4.0f,11,-1,"copy it here");
  else if ((count > 1) && (look > 0.5f)) gfx_text(TIMELINE_NAMES + wide * 8.0f + 8.0f,y + high * 0.5f + 4.0f,11,-1,"click again to follow the song");
}

// call it before timeline_mouse, and not that one while mouse_keep[0] is 10. gives the number that was clicked (from 1), or the
// one that got a copy, below 0. or 0

static inline int timeline_click(float* const* patterns, int size, float* keep, float x, float y, int begin, int end, float w, float h) {
  const int at = timeline_number_at(x,y,w,h);
  if (begin && (y >= timeline_lanes_h(h))) { keep[0] = 10.0f; keep[1] = (float)at; return 0; }
  if (!end || (keep[0] != 10.0f) || (at < 0) || (keep[1] < 0.0f)) return 0;
  if (at == (int)keep[1]) return at + 1;
  for (int i=0; i<size; i++) patterns[at][i] = patterns[(int)keep[1]][i];
  return -1 - at;
}
