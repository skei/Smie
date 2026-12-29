# the last bars of the sound, around a circle, in time with the song. the hand shows where we are, and the beats are
# lines from the middle. what is marked gets another color: wire cut from a stutter to mark. made after sa_botage in SA_Toolkit2

module round_wave
group look
in signal left
in signal right = left
in signal mark                                             # another color while this is above 0
in param beats = 4 min 1 max 16 face number show whole     # once around
in param zoom = 1 min 0.1 max 20 scale log
size 200 200
state:
    float least[720];
    float most[720];
    float marked[720];
    float low;
    float high;
    float is_marked;
    float place;             // 0 to 1, where the hand is
    int at;
    int started;
sample:
    const double turn = song_beat / floor(beats + 0.5f);
    const float x = 0.5f * (left + right);
    int now;
    s.place = (float)(turn - floor(turn));
    now = (int)(s.place * 720.0f);
    if (now > 719) now = 719;
    if (!s.started || (now != s.at)) {
      int from = s.at;
      if (!s.started || ((now - from + 720) % 720 > 8)) from = (now + 719) % 720;       // the song went to another place
      for (int i=from; i!=now; i=(i+1)%720) { s.least[i] = s.low; s.most[i] = s.high; s.marked[i] = s.is_marked; }
      s.low = s.high = x;
      s.is_marked = 0.0f;
      s.at = now;
      s.started = 1;
    }
    if (x < s.low) s.low = x;
    if (x > s.high) s.high = x;
    if (mark > 0.0f) s.is_marked = 1.0f;
gfx:
    const float mx = gfx_w * 0.5f, my = gfx_h * 0.5f;
    const float size = fminf(gfx_w,gfx_h) * 0.5f - 3.0f;
    const float middle = size * 0.66f, much = size * 0.33f;
    const int count = (int)(beats + 0.5f);
    const float hand = 6.2831853f * s.place;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_width(1);
    for (int i=0; i<count; i++) {
      const float a = 6.2831853f * (float)i / (float)count;
      gfx_theme(gfx_dim,(i == 0) ? 0.8f : 0.35f);
      gfx_line(mx + sinf(a) * size * 0.3f,my - cosf(a) * size * 0.3f,mx + sinf(a) * size,my - cosf(a) * size);
    }
    gfx_theme(gfx_dim,0.3f);
    gfx_circle(mx,my,middle);
    gfx_width(fmaxf(size * 0.01f,1.0f));
    for (int kind=0; kind<2; kind++) {
      for (int part=0; part<8; part++) {                   // what is oldest is weakest
        gfx_theme(kind ? gfx_second : gfx_accent,1.0f - 0.09f * (float)part);
        gfx_begin();
        for (int i=0; i<90; i++) {
          const int at = (s.at - 1 - part * 90 - i + 1440) % 720;
          const float a = 6.2831853f * ((float)at + 0.5f) / 720.0f;
          const float x = sinf(a), y = -cosf(a);
          float from = s.least[at] * zoom, to = s.most[at] * zoom;
          if ((s.marked[at] > 0.5f) != (kind == 1)) continue;
          from = middle + much * ((from < -1.0f) ? -1.0f : (from > 1.0f) ? 1.0f : from) - 0.5f;
          to = middle + much * ((to < -1.0f) ? -1.0f : (to > 1.0f) ? 1.0f : to) + 0.5f;
          gfx_move(mx + x * from,my + y * from);
          gfx_to(mx + x * to,my + y * to);
        }
        gfx_stroke();
      }
    }
    gfx_theme(gfx_bright,0.9f);
    gfx_width(1.5f);
    gfx_line(mx,my,mx + sinf(hand) * size,my - cosf(hand) * size);
    gfx_disc(mx,my,size * 0.03f + 1.0f);
