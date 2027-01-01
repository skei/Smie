# remembers the last beats of the sound, and plays any part of them. hold the mouse on a slice in the picture and it is repeated, and drag for a longer
# piece. or open the gate, and it plays from from to until. with chance it jumps to other slices by itself. all of it is in time with the song.
# when nothing is held, the sound goes through as it is. made after sa_botage in SA_Toolkit2

module buffer
group effects
uses gfx widgets
main chance slices speed
values touch 1 = 0 min 0 max 1                                 # the mouse is down
in signal left
in signal right = left
in signal gate                                                 # plays the piece as long as it is open
in param from = 0 min 0 max 1                                  # where the piece begins and ends, in the picture
in param until = 0.125 min 0 max 1
in param beats = 4 min 1 max 16 face number show whole         # how much it remembers
in param slices = 2 min 1 max 8 face number show whole         # in each beat
in param speed = 1 min 0.25 max 4 scale log
in param reverse = 0 min 0 max 1 show off/on
in param chance = 0 min 0 max 1                                # how often a slice is another one than it should be
in param backwards = 0.2 min 0 max 1                           # and how often those are played backwards
in param hold = 0 min 0 max 1 show off/on                      # remembers what is there now, and nothing new
out signal left_out
out signal right_out
out signal active                                              # 1 while it plays from what it remembers
size 420 130
include:
    enum { buffer_size = 1048576, buffer_bins = 256 };
    static float buffer_read(const float* list, double at, int length) {
      const int i = (int)at;
      const float x = (float)(at - (double)i);
      const float a = list[(i > 0) ? i - 1 : 0], b = list[i], c = list[(i + 1 < length) ? i + 1 : length - 1], d = list[(i + 2 < length) ? i + 2 : length - 1];
      return b + 0.5f * x * (c - a + x * (2.0f * a - 5.0f * b + 4.0f * c - d + x * (3.0f * (b - c) + d - a)));
    }
    static float buffer_random(uint32_t* seed) { *seed = *seed * 1664525u + 1013904223u; return (float)(*seed >> 8) / 16777216.0f; }
state:
    float sound[2][buffer_size];         // 21 s at 48 kHz. the place in it is the place in the song, so the picture stands still
    float loud[buffer_bins];             // for the picture
    int bin;
    int at;                              // where it writes
    int count;                           // of all the slices
    int slice;                           // where the song is
    int is_full;                         // all of it has been recorded
    int other;                           // the slice that chance has chosen, or -1
    int is_back;
    int was_on;
    double pos;                          // how far into the piece it plays
    float last[2], jump[2];              // from one place to another without a click
    float fall;
    float first, end;                    // the piece that is played, 0 to 1, for the picture
    float where;
    float now;                           // the song
    uint32_t seed;
init:
    s.at = s.bin = s.slice = s.other = -1;
    s.fall = expf(-1.0f / (0.0015f * sr));
    s.seed = 7u + copy_seed;
sample:
    const float in[2] = { left, right };
    const double beat = 60.0 / fmaxf(song_tempo,10.0f) * sr;
    int whole = (int)(beats + 0.5f);
    while ((whole > 1) && ((double)whole * beat > (double)buffer_size)) whole /= 2;       // no room for all of it, when the song is very slow
    const int length = (int)fmin(fmax((double)whole * beat,1024.0),(double)buffer_size), count = whole * (int)(slices + 0.5f);
    s.count = count;
    double place = song_beat / (double)whole;
    place -= floor(place);
    int want = (int)(place * (double)length);
    if (want >= length) want = length - 1;
    int at = (s.at >= 0) ? s.at + 1 : want;
    if ((at >= length) || (at - want > 2) || (want - at > 2)) {
      if ((s.at >= length - 4) && (want < 4) && (hold < 0.5f)) for (int i=s.at+1; i<length; i++) { s.sound[0][i] = left; s.sound[1][i] = right; }     // all the way to the end
      if (at >= length) s.is_full = 1;
      at = want;
    }
    s.at = at;
    s.now = (float)place;

    // which slice is it, and is it played as it is?

    const int slice = (int)((double)at / (double)length * (double)count);
    const int is_new = (slice != s.slice);
    if (is_new) {
      s.slice = slice;
      const float a = buffer_random(&s.seed), b = buffer_random(&s.seed), c = buffer_random(&s.seed);
      const int most = s.is_full ? count : slice;              // the first time, only what is there
      s.other = ((a < chance) && (most > 0)) ? (int)(b * (float)most) : -1;
      if (s.other >= count) s.other = count - 1;
      s.is_back = (c < backwards);
    }
    const int is_held = (gate > 0.5f) || (touch[0] > 0.5f), is_on = is_held ? 1 : (s.other >= 0) ? 2 : 0;
    int is_edge = (is_on != s.was_on) || ((is_on == 2) && is_new);
    if (is_edge) s.pos = 0.0;
    s.was_on = is_on;

    if ((hold < 0.5f) && !is_held) {                          // a piece that is held stays as it is
      const int bin = (int)((int64_t)at * buffer_bins / length);
      if (bin != s.bin) { s.bin = bin; s.loud[bin] = 0.0f; }
      s.loud[bin] = fmaxf(s.loud[bin],fmaxf(fabsf(left),fabsf(right)));
      s.sound[0][at] = left;
      s.sound[1][at] = right;
    }

    float raw[2] = { left, right };
    if (is_on) {
      int a = s.other, b = s.other + 1;
      if (is_on == 1) {
        a = (int)(fminf(from,until) * (float)count + 0.01f);
        b = (int)ceilf(fmaxf(from,until) * (float)count - 0.01f);
        if (a > count - 1) a = count - 1;
        if (b <= a) b = a + 1;
      }
      const double begin = (double)a / (double)count * (double)length, size = (double)(b - a) / (double)count * (double)length;
      if (s.pos >= size) { s.pos -= size * floor(s.pos / size); is_edge = 1; }
      const int is_back = (is_on == 1) ? (reverse > 0.5f) : s.is_back;
      double play = begin + (is_back ? size - 1.0 - s.pos : s.pos);
      play = fmin(fmax(play,0.0),(double)(length - 1));
      for (int i=0; i<2; i++) raw[i] = buffer_read(s.sound[i],play,length);
      s.pos += speed;
      s.first = (float)a / (float)count;
      s.end = (float)b / (float)count;
      s.where = (float)(play / (double)length);
    }
    for (int i=0; i<2; i++) {
      s.jump[i] = is_edge ? s.last[i] - raw[i] : s.jump[i] * s.fall;
      s.last[i] = raw[i] + s.jump[i];
    }
    left_out = s.last[0];
    right_out = s.last[1];
    active = is_on ? 1.0f : 0.0f;
gfx:
    const float w = gfx_w, h = gfx_h;
    const int count = (s.count > 0) ? s.count : (int)(beats + 0.5f) * (int)(slices + 0.5f);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    for (int i=0; i<count; i++) {
      if ((i / (int)(slices + 0.5f)) & 1) continue;
      gfx_theme(gfx_dim,0.12f);
      gfx_rect(w * (float)i / (float)count,0,w / (float)count,h);
    }
    if (mouse_over && !mouse_down) {
      gfx_theme(gfx_bright,0.12f);
      gfx_rect(w * floorf(mouse_x / w * (float)count) / (float)count,0,w / (float)count,h);
    }
    if (s.was_on) {
      gfx_theme(gfx_second,0.35f);
      gfx_rect(w * s.first,0,w * (s.end - s.first),h);
    }
    for (int i=0; i<buffer_bins; i++) {
      const float high = fmaxf(fminf(s.loud[i],1.0f) * h * 0.94f,1.0f), middle = ((float)i + 0.5f) / (float)buffer_bins;
      const int is_in = s.was_on && (middle >= s.first) && (middle < s.end);
      gfx_theme(is_in ? gfx_second : gfx_accent,1.0f);
      gfx_rect(w * (float)i / (float)buffer_bins,(h - high) * 0.5f,fmaxf(w / (float)buffer_bins - 0.4f,0.6f),high);
    }
    gfx_width(1);
    for (int i=1; i<count; i++) {
      gfx_theme(gfx_dim,(i % (int)(slices + 0.5f)) ? 0.2f : 0.5f);
      gfx_line(w * (float)i / (float)count,0,w * (float)i / (float)count,h);
    }
    if (s.at >= 0) {
      gfx_theme(gfx_bright,s.was_on ? 0.4f : 0.9f);
      gfx_line(w * s.now,0,w * s.now,h);
    }
    if (s.was_on) {
      gfx_theme(gfx_bright,1.0f);
      gfx_width(2);
      gfx_line(w * s.where,0,w * s.where,h);
    }
mouse:
    const int count = (s.count > 0) ? s.count : (int)(beats + 0.5f) * (int)(slices + 0.5f);
    int i = (int)(widget_limit(mouse_x / gfx_w) * (float)count);
    if (i > count - 1) i = count - 1;
    if (mouse_begin) mouse_keep[0] = (float)i;
    if (mouse_down) {
      const int held = (int)mouse_keep[0];
      from = (float)((i < held) ? i : held) / (float)count;
      until = (float)(((i > held) ? i : held) + 1) / (float)count;
      touch[0] = 1.0f;
    }
    if (mouse_end) touch[0] = 0.0f;
