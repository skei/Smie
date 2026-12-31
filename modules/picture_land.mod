# a picture as a landscape, and a point that runs around in it, once for each wave. what is light is high, and what is dark is low, and how high it is,
# is the sound. choose your own .png or .jpg. drag the loop to another place, and drag its edge, or use the wheel, to make it larger: small and soft
# spots are soft, large loops over sharp edges are bright. the picture can slide away under the loop by itself, and be turned. connect a picture to
# look, and it is played while it moves

module picture_land
group sources
uses image landscape landscape_look gfx
file image picture
main x y size color
in param freq = 110 min 20 max 10000 unit Hz scale log
in param x = 0.4 smooth 0.02                                # where the middle of the loop is
in param y = 0.5 smooth 0.02
in param size = 0.4 min 0.01 max 1 smooth 0.02
in param narrow = 0 min 0 max 1 smooth 0.02                 # 0 is round, and 1 is a line, back and forth
in param turn = 0 min 0 max 1 smooth 0.02                   # 1 is all the way around
in param loops = 1 min 1 max 5 face number show whole       # 2 is an 8, and more is more crossings
in param color = 0 min 0 max 4 show light/red/green/blue/red-blue      # what is high. red-blue is red in the left side, and blue in the right
in param soft = 0 min 0 max 4 smooth 0.02                   # takes away the small details in the picture
in param slide_x = 0 min -2 max 2 unit Hz                   # the picture moves by itself, this many times across in a second
in param slide_y = 0 min -2 max 2 unit Hz
in param wide = 0.3 smooth 0.02                             # left and right run beside each other
in picture look                                             # a moving picture on a wire, instead of the file
in signal fm                                                # added to the frequency, in Hz
in signal move_x                                            # added to the place, for an lfo or an envelope. it comes in again on the other side
in signal move_y
in signal grow                                              # added to the size
in values path like path                                    # used instead of the loop, if something is connected: draw one in xy_pad
out signal left_out
out signal right_out
size 260 170
include:
    typedef struct { const float* land; const float (*image)[image_all]; const moving_look* look; int color; } picture_land_seen;
    static float picture_land_see(const void* user, float x, float y, float* rgb) {
      const picture_land_seen* seen = (const picture_land_seen*)user;
      if (seen->look) {
        for (int i=0; i<3; i++) rgb[i] = 0.12f + 0.88f * moving_seen(seen->look,i,x,y);
        return 2.0f * moving_seen(seen->look,seen->color,x,y) - 1.0f;
      }
      const int at = ((int)(image_part(y) * 255.99f)) * image_size + (int)(image_part(x) * 255.99f);
      for (int i=0; i<3; i++) rgb[i] = 0.12f + 0.88f * seen->image[i + 1][at];
      return landscape_smooth(seen->land + 256 * 256,128,x,y);
    }
    /* the colors in the param are light, red, green and blue, and on a wire red is the first */
    static inline int picture_land_color(int kind, int side) { return (kind < 1) ? moving_light : (kind < 4) ? kind - 1 : side ? moving_blue : moving_red; }
tables:
    float image[image_colors][image_all];
    float land[image_colors][landscape_all];
prepare:
    image_load(files.image,tables.image);
    for (int i=0; i<image_colors; i++) {
      for (int j=0; j<image_all; j++) tables.land[i][j] = tables.image[i][j];
      landscape_soften(tables.land[i]);
    }
state:
    landscape_path path;    // the one that comes in
    landscape_sound sound[2];
    moving_look look;
    double slid_x, slid_y;    // how far the picture has gone by itself
    float phase;
    float fall, follow;
    float much;             // how fast it runs
    float radius;           // the last one, and how many details there were
    float level;
    float seen_x;           // for the picture
    float seen_y;
    float seen_size;
    float turn, turn_c, turn_d;
    int side, started, wait;
init:
    s.fall = 1.0f - 6.2831853f * 8.0f / sr;
    s.follow = 1.0f - expf(-1.0f / (0.015f * sr));
    s.level = 1.0f;
    s.turn_c = 1.0f;
block:
    landscape_path_move(&s.path,narrow);
    if (!s.started) s.radius = 0.5f * size * size;
    s.side = !s.side;
    if (!wired_look) for (int side=0; side<2; side++) {     // how much goes up and down along the loop?
      if (s.started && (side == s.side)) continue;          // one of them each time is enough
      const int kind = (int)(color + 0.5f);
      const float* land = tables.land[(kind < 4) ? kind : side ? 3 : 1];
      const float px = x + s.seen_x + (side ? 0.08f : -0.08f) * wide, py = y + s.seen_y + (side ? 0.04f : -0.04f) * wide;
      float heights[16];
      for (int i=0; i<16; i++) {
        float dx, dy;
        landscape_place(&s.path,(float)i / 16.0f + 0.01f,loops,narrow,s.turn_c,s.turn_d,&dx,&dy);
        heights[i] = landscape_read(land,s.level,px + dx * s.radius,py + dy * s.radius);
      }
      landscape_loud(&s.sound[side],heights,16);
    }
sample:
    if (values_is_new(path,&s.path.seen)) landscape_path_new(&s.path,path ? path->now : 0,path ? path->rows : 0,path ? path->size : 0);
    const int kind = (int)(color + 0.5f);
    const float step = fminf(fmaxf((freq + fm) / sr,-0.45f),0.45f);
    const float big = fminf(fmaxf(size + grow,0.0f),1.0f), much = 6.2831853f * fabsf(step) * landscape_around(&s.path,loops,narrow) * (float)landscape_size;
    s.much = s.started ? s.much + s.follow * (much - s.much) : much;                        // a pitch that jumps doesn't make the loop jump
    const float radius = look ? 0.5f * big * big / sqrtf(1.0f + 0.04f * big * big * big * big * s.much * s.much) : landscape_radius(big,s.much), level = fmaxf(landscape_level(radius * s.much),soft);
    float dx, dy, made[2];
    if (turn != s.turn) { s.turn = turn; s.turn_c = cosf(6.2831853f * turn); s.turn_d = sinf(6.2831853f * turn); }
    landscape_place(&s.path,s.phase,loops,narrow,s.turn_c,s.turn_d,&dx,&dy);
    s.slid_x += (double)(slide_x / sr);
    s.slid_y += (double)(slide_y / sr);
    if (fabs(s.slid_x) > 1.0) s.slid_x -= (s.slid_x > 0.0) ? 1.0 : -1.0;
    if (fabs(s.slid_y) > 1.0) s.slid_y -= (s.slid_y > 0.0) ? 1.0 : -1.0;
    s.seen_x = fminf(fmaxf(move_x,-1000.0f),1000.0f) + (float)s.slid_x;
    s.seen_y = fminf(fmaxf(move_y,-1000.0f),1000.0f) + (float)s.slid_y;
    s.seen_size = grow;
    if (look && (--s.wait <= 0)) {                          // the same as in block:, for a picture that moves
      s.wait = 256;
      s.side = !s.side;
      for (int side=0; side<2; side++) {
        if (s.started && (side == s.side)) continue;
        const float px = x + s.seen_x + (side ? 0.08f : -0.08f) * wide, py = y + s.seen_y + (side ? 0.04f : -0.04f) * wide;
        float heights[2][16], low[2] = { 9.0f, 9.0f }, high[2] = { -9.0f, -9.0f };
        for (int i=0; i<16; i++) {
          float ax, ay;
          landscape_place(&s.path,(float)i / 16.0f + 0.01f,loops,narrow,s.turn_c,s.turn_d,&ax,&ay);
          const moving_four four = moving_around(px + ax * radius,py + ay * radius);
          for (int j=0; j<2; j++) {                         // the newest picture hasn't been heard yet, so it is quiet in time if it is louder
            heights[j][i] = 2.0f * moving_sum(j ? look->now : look->before,&four,picture_land_color(kind,side)) - 1.0f;
            low[j] = fminf(low[j],heights[j][i]);
            high[j] = fmaxf(high[j],heights[j][i]);
          }
        }
        landscape_loud(&s.sound[side],heights[(high[1] - low[1] > high[0] - low[0]) ? 1 : 0],16);
        s.sound[side].want = fminf(s.sound[side].want,2.5f);                       // what is almost black isn't made very loud
      }
    }
    if (look) moving_see(&s.look,look);
    for (int i=0; i<2; i++) {
      const float side = (i ? 0.08f : -0.08f) * wide;
      if (look) made[i] = landscape_out(&s.sound[i],2.0f * moving_smooth(look,picture_land_color(kind,i),x + s.seen_x + side + dx * radius,y + s.seen_y + dy * radius + 0.5f * side) - 1.0f,s.fall,s.follow);
      else made[i] = landscape_out(&s.sound[i],landscape_read(tables.land[(kind < 4) ? kind : i ? 3 : 1],level,x + s.seen_x + side + dx * radius,y + s.seen_y + dy * radius + 0.5f * side),s.fall,s.follow);
    }
    s.started = 1;
    s.radius = radius;
    s.level = level;
    left_out = made[0];
    right_out = made[1];
    s.phase += step;
    s.phase -= floorf(s.phase);
    if (s.phase >= 1.0f) s.phase = 0.0f;
gfx:
    const int kind = (int)(color + 0.5f), is_hot = mouse_over || mouse_down;
    const float big = fminf(fmaxf(size + s.seen_size,0.0f),1.0f);
    const picture_land_seen seen = { tables.land[(kind < 4) ? kind : 0], tables.image, wired_look ? &s.look : 0, picture_land_color((kind < 4) ? kind : 0,0) };
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_clip(0,0,gfx_w,gfx_h);
    landscape_draw(gfx,picture_land_see,&seen,gfx_w,gfx_h);
    landscape_loop_path(gfx,&s.path,picture_land_see,&seen,x + s.seen_x,y + s.seen_y,0.5f * big * big,loops,narrow,turn,is_hot,gfx_w,gfx_h);
mouse:
    landscape_mouse(&x,&y,&size,mouse_keep,mouse_x / gfx_w,mouse_y / gfx_h,mouse_move_x / gfx_w,mouse_move_y / gfx_h,mouse_wheel,mouse_shift,mouse_begin,mouse_down);
    if (mouse_twice) { x = 0.4f; y = 0.5f; size = 0.4f; mouse_keep[0] = 0.0f; }
