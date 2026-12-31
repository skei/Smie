# a pad to drag in, like on a touch screen: x is to the right, and y is up. the gate is open while you hold it, or connect a wire to x and y to
# move the dot with something else. choose path, and it moves by itself along the points that you put there, in time with the song or in seconds:
# click in an empty place for a new point, drag them, and a double-click takes one away

module xy_pad
group controls
uses gfx widgets
picture back                                                   # your own pictures, if you like: behind it, and the dot
picture dot
main x y play beats
values path_x 32 = 0 min 0 max 1
values path_y 32 = 0 min 0 max 1
values points 1 = 0 min 0 max 32                               # 0 is the path it begins with
values touch 1 = 0 min 0 max 1                                 # it is held now
in param x = 0.5 min 0 max 1
in param y = 0.5 min 0 max 1
in param play = 0 min 0 max 1 show hand/path
in param let_go = 0 min 0 max 1 show stays/middle              # where the dot goes when you let it go
in param clock = 0 min 0 max 1 show song/seconds               # what the path follows
in param beats = 8 min 0.25 max 64 face number                 # how long the path takes. 1 is a quarter note
in param seconds = 4 min 0.05 max 60 unit s scale log          # the same, when the clock is seconds
in param way = 0 min 0 max 1 show around/back                  # round and round, or to the end and back again
in param pace = 0 min 0 max 1 show even/points                 # the same speed all the way, or the same time from each point to the next, so they are in time
in param round = 1 min 0 max 1                                 # 0 is straight lines
in param glide = 10 min 0 max 2000 unit ms                     # makes it follow slowly
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out signal x_out
out signal y_out
out signal gate                                                # 1 while you hold it, or while the path is moving
out values path like path                                      # all of the path, once around, also when it isn't the one that moves the dot. for terrain
size 240 220
state:
    float tx[WIDGET_TABLE], ty[WIDGET_TABLE];                  // the path
    float path_x[32], path_y[32], points, round, way, pace;    // what they were made from
    float now_x, now_y;
    double place;                                              // in the path, for seconds
    float trail_x[48], trail_y[48];                            // where it was, for the picture
    float count;
    uint32_t pos;
    int started;
    float list[2 * 128], room[4 * 128];
    values_maker maker;
block:
    const int is_closed = (way < 0.5f), is_even = (pace < 0.5f);
    if (!s.started || memcmp(s.path_x,path_x,sizeof(s.path_x)) || memcmp(s.path_y,path_y,sizeof(s.path_y)) || (s.points != points[0]) || (s.round != round) || (s.way != way) || (s.pace != pace)) {
      memcpy(s.path_x,path_x,sizeof(s.path_x));
      memcpy(s.path_y,path_y,sizeof(s.path_y));
      s.points = points[0];
      s.round = round;
      s.way = way;
      s.pace = pace;
      widget_path_table(path_x,path_y,points[0],is_closed,round,is_even,s.tx,s.ty);
      for (int i=0; i<128; i++) {
        const float place = is_closed ? (float)i / 128.0f : 1.0f - fabsf((float)i / 64.0f - 1.0f);
        s.list[i] = widget_table_read(s.tx,place);
        s.list[128 + i] = widget_table_read(s.ty,place);
      }
      values_give(&s.maker,s.room,s.list,2,128);
    }
sample:
    float to_x = x, to_y = y;
    gate = touch[0];
    if (play > 0.5f) {
      const int goes = (free > 0.5f) || song_playing;
      double place = song_beat / beats;
      if (clock > 0.5f) {
        if (goes) s.place += 1.0 / (double)(seconds * sr);
        s.place -= floor(s.place);
        place = s.place;
      }
      place -= floor(place);
      if (way > 0.5f) place = 1.0 - fabs(2.0 * place - 1.0);
      to_x = widget_table_read(s.tx,(float)place);
      to_y = widget_table_read(s.ty,(float)place);
      gate = goes ? 1.0f : 0.0f;
    }
    if (!s.started) {
      s.now_x = to_x;
      s.now_y = to_y;
      for (int i=0; i<48; i++) { s.trail_x[i] = to_x; s.trail_y[i] = to_y; }
      s.started = 1;
    }
    const float speed = (glide > 0.02f) ? 1.0f - expf(-1000.0f / (glide * sr)) : 1.0f;
    s.now_x += speed * (to_x - s.now_x);
    s.now_y += speed * (to_y - s.now_y);
    x_out = s.now_x;
    y_out = s.now_y;
    path = values_end(&s.maker,s.room,sr);
    s.count += 1.0f;
    if (s.count > 0.016f * sr) {
      s.count = 0.0f;
      s.trail_x[s.pos % 48u] = s.now_x;
      s.trail_y[s.pos % 48u] = s.now_y;
      s.pos += 1u;
    }
gfx:
    const float w = gfx_w, h = gfx_h;
    const int is_path = (play > 0.5f);
    if (!widget_back(gfx,back,0,0,w,h)) widget_grid(gfx,0,0,w,h,8,8);
    if (is_path) {
      const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? widget_path_at(path_x,path_y,points[0],mouse_x,mouse_y,0,0,w,h) : 0;
      widget_path_draw(gfx,path_x,path_y,points[0],s.tx,s.ty,hot,0,0,w,h);
    }
    gfx_width(2);
    for (int i=1; i<48; i++) {
      const uint32_t a = (s.pos + (uint32_t)i - 1u) % 48u, b = (s.pos + (uint32_t)i) % 48u;
      gfx_theme(gfx_second,0.8f * (float)i / 48.0f);
      gfx_line(w * s.trail_x[a],h * (1.0f - s.trail_y[a]),w * s.trail_x[b],h * (1.0f - s.trail_y[b]));
    }
    const int is_hot = is_path || (touch[0] > 0.5f) || mouse_down;
    if (!widget_dot(gfx,dot,w * widget_limit(s.now_x),h * (1.0f - widget_limit(s.now_y)),30,is_hot)) widget_pad_draw(gfx,s.now_x,s.now_y,is_hot,0,0,w,h);
mouse:
    if (play > 0.5f) {
      float count = points[0];
      if (widget_path_mouse(path_x,path_y,&count,way < 0.5f,round,mouse_keep,mouse_x,mouse_y,mouse_begin,mouse_down,mouse_twice,0,0,gfx_w,gfx_h)) points[0] = count;
      touch[0] = 0.0f;
    }
    else {
      if (mouse_down) {
        x = widget_pad_x(mouse_x,0,gfx_w);
        y = widget_pad_y(mouse_y,0,gfx_h);
        touch[0] = 1.0f;
      }
      if (mouse_end) {
        touch[0] = 0.0f;
        if (let_go > 0.5f) x = y = 0.5f;
      }
    }
