# a landscape that is never still: soft waves that move through each other, calculated while it plays, and a point that runs around in it, once for
# each wave of the sound. how high the ground is there, is the sound. so the sound moves too, slowly or fast. drag the loop in the picture, or its edge.
# picture_plasma into picture_land looks almost the same, and you can change the picture on the way. this one is cleaner, and much lighter to calculate

module plasma_land
group sources
uses landscape landscape_look gfx
main size speed detail bend
in param freq = 110 min 20 max 10000 unit Hz scale log
in param x = 0.4 smooth 0.02                                # where the middle of the loop is
in param y = 0.5 smooth 0.02
in param size = 0.45 min 0.01 max 1 smooth 0.02
in param narrow = 0 min 0 max 1 smooth 0.02                 # 0 is round, and 1 is a line, back and forth
in param turn = 0 min 0 max 1 smooth 0.02                   # 1 is all the way around
in param loops = 1 min 1 max 5 face number show whole       # 2 is an 8, and more is more crossings
in param speed = 0.3 min 0 max 5                            # how fast the ground moves. 0 stands still
in param detail = 0.3 min 0 max 1 smooth 0.02               # how much of the small waves
in param bend = 0.3 min 0 max 1 smooth 0.02                 # the waves are bent by each other
in param hue = 0.55 min 0 max 1                             # the colors
in param wide = 0.3 smooth 0.02                             # left and right run beside each other
in signal fm                                                # added to the frequency, in Hz
in signal move_x                                            # added to the place, for an lfo or an envelope
in signal move_y
in signal grow                                              # added to the size
in values path like path                                    # used instead of the loop, if something is connected: draw one in xy_pad
out signal left_out
out signal right_out
size 260 170
include:
    /* how high the ground is. x, y and the time are in rounds */
    static inline float plasma_land_height(float x, float y, float time, float detail, float bend) {
      const float a = bend * 0.35f * landscape_sin(x + y - time), b = bend * 0.35f * landscape_sin(2.0f * x - y + 2.0f * time);
      return 0.42f * landscape_sin(x + a + time) + 0.34f * landscape_sin(2.0f * y + b - time) + 0.24f * landscape_sin(x - y + a + 2.0f * time + 0.3f)
           + detail * (0.3f * landscape_sin(4.0f * x + 2.0f * y + b - 3.0f * time) + 0.22f * landscape_sin(5.0f * y - 3.0f * x + a + 4.0f * time + 0.1f));
    }
    typedef struct { float time, detail, bend, hue; } plasma_land_seen;
    static float plasma_land_see(const void* user, float x, float y, float* rgb) {
      const plasma_land_seen* seen = (const plasma_land_seen*)user;
      const float height = 0.85f * plasma_land_height(x,y,seen->time,seen->detail,seen->bend);
      for (int i=0; i<3; i++) rgb[i] = gfx_hue_part(seen->hue + 0.16f * height,0.85f,0.55f + 0.12f * height,i);
      return height;
    }
state:
    landscape_path path;    // the one that comes in
    landscape_sound sound[2];
    double time;
    float phase;
    float fall, follow;
    float much, radius;
    float seen_x, seen_y, seen_size;      // for the picture
    float turn, turn_c, turn_d;
    int side, started;
init:
    s.fall = 1.0f - 6.2831853f * 8.0f / sr;
    s.follow = 1.0f - expf(-1.0f / (0.015f * sr));
    s.turn_c = 1.0f;
block:
    landscape_path_move(&s.path,narrow);
    if (!s.started) s.radius = 0.5f * size * size;
    s.side = !s.side;
    for (int side=0; side<2; side++) {                      // how much goes up and down along the loop?
      if (s.started && (side == s.side)) continue;
      const float px = x + s.seen_x + (side ? 0.08f : -0.08f) * wide, py = y + s.seen_y + (side ? 0.04f : -0.04f) * wide;
      float heights[16];
      for (int i=0; i<16; i++) {
        float dx, dy;
        landscape_place(&s.path,(float)i / 16.0f + 0.01f,loops,narrow,s.turn_c,s.turn_d,&dx,&dy);
        heights[i] = plasma_land_height(px + dx * s.radius,py + dy * s.radius,(float)s.time,detail,bend);
      }
      landscape_loud(&s.sound[side],heights,16);
    }
sample:
    if (values_is_new(path,&s.path.seen)) landscape_path_new(&s.path,path ? path->now : 0,path ? path->rows : 0,path ? path->size : 0);
    const float step = fminf(fmaxf((freq + fm) / sr,-0.45f),0.45f);
    const float big = fminf(fmaxf(size + grow,0.0f),1.0f), much = 6.2831853f * fabsf(step) * landscape_around(&s.path,loops,narrow) * 256.0f;
    s.much = s.started ? s.much + s.follow * (much - s.much) : much;
    const float radius = landscape_radius(big,s.much);
    float dx, dy, made[2];
    if (turn != s.turn) { s.turn = turn; s.turn_c = cosf(6.2831853f * turn); s.turn_d = sinf(6.2831853f * turn); }
    landscape_place(&s.path,s.phase,loops,narrow,s.turn_c,s.turn_d,&dx,&dy);
    s.time += (double)(0.1f * speed / sr);
    if (s.time >= 1.0) s.time -= 1.0;                       // all of the waves are back where they were
    s.seen_x = fminf(fmaxf(move_x,-1000.0f),1000.0f);
    s.seen_y = fminf(fmaxf(move_y,-1000.0f),1000.0f);
    s.seen_size = grow;
    for (int i=0; i<2; i++) {
      const float side = (i ? 0.08f : -0.08f) * wide;
      made[i] = landscape_out(&s.sound[i],plasma_land_height(x + s.seen_x + side + dx * radius,y + s.seen_y + dy * radius + 0.5f * side,(float)s.time,detail,bend),s.fall,s.follow);
    }
    s.started = 1;
    s.radius = radius;
    left_out = made[0];
    right_out = made[1];
    s.phase += step;
    s.phase -= floorf(s.phase);
    if (s.phase >= 1.0f) s.phase = 0.0f;
gfx:
    const int is_hot = mouse_over || mouse_down;
    const float big = fminf(fmaxf(size + s.seen_size,0.0f),1.0f);
    const plasma_land_seen seen = { (float)s.time, detail, bend, hue };
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_clip(0,0,gfx_w,gfx_h);
    landscape_draw(gfx,plasma_land_see,&seen,gfx_w,gfx_h);
    landscape_loop_path(gfx,&s.path,plasma_land_see,&seen,x + s.seen_x,y + s.seen_y,0.5f * big * big,loops,narrow,turn,is_hot,gfx_w,gfx_h);
mouse:
    landscape_mouse(&x,&y,&size,mouse_keep,mouse_x / gfx_w,mouse_y / gfx_h,mouse_move_x / gfx_w,mouse_move_y / gfx_h,mouse_wheel,mouse_shift,mouse_begin,mouse_down);
    if (mouse_twice) { x = 0.4f; y = 0.5f; size = 0.45f; mouse_keep[0] = 0.0f; }
