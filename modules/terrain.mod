# a landscape, and a point that runs around in it, once for each wave. how high the ground is there, is the sound. drag the loop in the
# picture to another place, and drag its edge, or use the wheel, to make it larger: small and flat is soft, large and steep is bright.
# land is 0 hills, 1 rings in water, 2 mountains, 3 cliffs, and between them is a mix

module terrain
group sources
main x y size land
in param freq = 110 min 20 max 10000 unit Hz scale log
in param x = 0.4 smooth 0.02                                # where the middle of the loop is
in param y = 0.5 smooth 0.02
in param size = 0.35 min 0.01 max 1 smooth 0.02
in param narrow = 0 min 0 max 1 smooth 0.02                 # 0 is round, and 1 is a line, back and forth
in param turn = 0 min 0 max 1 smooth 0.02                   # 1 is all the way around
in param loops = 1 min 1 max 5 face number show whole       # 2 is an 8, and more is more crossings
in param land = 0 min 0 max 3 smooth 0.02
in param wide = 0.3 smooth 0.02                             # left and right run beside each other
in signal fm                                                # added to the frequency, in Hz
in signal move_x                                            # added to the place, for an lfo or an envelope. it comes in again on the other side
in signal move_y
in signal grow                                              # added to the size
in values path like path                                    # used instead of the loop, if something is connected: draw one in xy_pad
out signal left_out
out signal right_out
size 260 170
include:
    enum { terrain_size = 256, terrain_levels = 6, terrain_all = 256 * 256 + 128 * 128 + 64 * 64 + 32 * 32 + 16 * 16 + 8 * 8 };
    static float terrain_noise(int x, int y, int size) {                                  /* -1 to 1, and the edges fit */
      uint32_t n = (uint32_t)(((y % size) + size) % size) * 2654435761u ^ (uint32_t)(((x % size) + size) % size) * 2246822519u ^ (uint32_t)size * 3266489917u;
      n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; n ^= n >> 16;
      return (float)(n >> 8) / 8388608.0f - 1.0f;
    }
    /* how high the ground is. x and y are 0 to 1, and the next one of the same begins there */
    static float terrain_make(int land, float x, float y) {
      const float pi2 = 6.2831853f;
      if (land == 0) return 0.55f * sinf(pi2 * x) * cosf(pi2 * y) + 0.3f * sinf(pi2 * (2.0f * x + y) + 1.0f) + 0.2f * cosf(pi2 * (x - 3.0f * y)) + 0.1f * sinf(pi2 * (4.0f * x + 2.0f * y));
      if (land == 1) {
        const float a = 0.5f - 0.5f * cosf(pi2 * (x - 0.5f)), b = 0.5f - 0.5f * cosf(pi2 * (y - 0.5f));       /* 0 in the middle */
        const float away = sqrtf(a + b);
        return cosf(pi2 * 3.0f * away) * (1.0f - 0.45f * away);
      }
      if (land == 2) {
        float sum = 0.0f, much = 0.75f;
        for (int size=3; size<=48; size*=2) {
          const float px = x * (float)size, py = y * (float)size;
          const int ix = (int)floorf(px), iy = (int)floorf(py);
          float a = px - (float)ix, b = py - (float)iy;
          a = a * a * (3.0f - 2.0f * a);
          b = b * b * (3.0f - 2.0f * b);
          const float one = terrain_noise(ix,iy,size) * (1.0f - a) + terrain_noise(ix + 1,iy,size) * a;
          const float two = terrain_noise(ix,iy + 1,size) * (1.0f - a) + terrain_noise(ix + 1,iy + 1,size) * a;
          sum += much * (one * (1.0f - b) + two * b);
          much *= 0.5f;
        }
        return sum;
      }
      return 0.12f * sinf(pi2 * (x + y)) + 0.1f * cosf(pi2 * (2.0f * x - y)) + 0.45f * tanhf(14.0f * sinf(pi2 * x + 0.8f * sinf(pi2 * y))) + 0.3f * tanhf(14.0f * sinf(pi2 * 2.0f * y + 0.5f)) + 0.25f * tanhf(12.0f * sinf(pi2 * (3.0f * x - y)));
    }
    static float terrain_part(float x) { const float part = x - (float)(int)x; return (part < 0.0f) ? part + 1.0f : part; }     /* what is after the comma. floorf is slow on old processors */
    /* a smooth curve through 4 x 4 points, in two landscapes at once. much is how much of each */
    static float terrain_read(const float* land1, const float* land2, float much1, float much2, int size, float x, float y) {
      const float px = terrain_part(x) * (float)size, py = terrain_part(y) * (float)size;
      const int ix = (int)px, iy = (int)py, mask = size - 1;
      const int x0 = (ix - 1) & mask, x1 = ix & mask, x2 = (ix + 1) & mask, x3 = (ix + 2) & mask;
      const float a = px - (float)ix, b = py - (float)iy;
      const float a0 = a * (-0.5f + a * (1.0f - 0.5f * a)), a1 = 1.0f + a * a * (1.5f * a - 2.5f), a2 = a * (0.5f + a * (2.0f - 1.5f * a)), a3 = a * a * (0.5f * a - 0.5f);
      const float bx[4] = { b * (-0.5f + b * (1.0f - 0.5f * b)), 1.0f + b * b * (1.5f * b - 2.5f), b * (0.5f + b * (2.0f - 1.5f * b)), b * b * (0.5f * b - 0.5f) };
      float sum1 = 0.0f, sum2 = 0.0f;
      for (int i=0; i<4; i++) {
        const float* row = land1 + ((iy + i - 1) & mask) * size;
        sum1 += bx[i] * (a0 * row[x0] + a1 * row[x1] + a2 * row[x2] + a3 * row[x3]);
      }
      if (much2 > 0.0f) for (int i=0; i<4; i++) {
        const float* row = land2 + ((iy + i - 1) & mask) * size;
        sum2 += bx[i] * (a0 * row[x0] + a1 * row[x1] + a2 * row[x2] + a3 * row[x3]);
      }
      return sum1 * much1 + sum2 * much2;
    }
    /* level: 0 has all the details, 1 half of them, and so on, so the sound has nothing above what it can have */
    static float terrain_height(const float* const* lands, float land, float level, float x, float y) {
      const int first = (land < 3.0f) ? (int)land : 2, whole = (level < (float)(terrain_levels - 1)) ? (int)level : terrain_levels - 2;
      const float mix = land - (float)first, part = level - (float)whole;
      int from = 0;
      float sum = 0.0f;
      for (int i=0; i<whole; i++) from += (terrain_size >> i) * (terrain_size >> i);
      for (int i=0; i<2; i++) {
        const float much = i ? part : 1.0f - part;
        const int size = terrain_size >> (whole + i);
        if (much > 0.0f) sum += terrain_read(lands[first] + from,lands[first + 1] + from,much * (1.0f - mix),much * mix,size,x,y);
        from += size * size;
      }
      return sum;
    }
    /* the loop around 0,0. phase is 0 to 1, and radius 1 is its largest */
    static void terrain_orbit(float phase, float loops, float narrow, float c, float d, float* x, float* y) {        /* c and d: cosine and sine of how far it is turned */
      const float a = 6.2831853f * phase;
      const float px = cosf(a), py = (1.0f - narrow) * sinf(a * loops);
      *x = px * c - py * d;
      *y = px * d + py * c;
    }
    /* the same, along a path that comes in: 129 places, the last is the first again */
    static void terrain_follow(const float* path, float phase, float narrow, float c, float d, float* x, float* y) {
      const float at = phase * 128.0f;
      const int i = (at < 127.0f) ? (int)at : 127;
      const float part = at - (float)i;
      const float px = path[i] + (path[i + 1] - path[i]) * part, py = (1.0f - narrow) * (path[129 + i] + (path[130 + i] - path[129 + i]) * part);
      *x = px * c - py * d;
      *y = px * d + py * c;
    }
    /* a high note can't have many overtones, so its loop is smaller. much: how fast it runs with a radius of 1, in points for each sample */
    static float terrain_radius(float size, float much) {
      const float radius = 0.5f * size * size, x = radius * much * 0.1f;
      return radius / sqrtf(1.0f + x * x);
    }
    /* in the picture: the ground is seen from the front and a little from above */
    static float terrain_screen_y(float y, float height, float h) { return h * (0.26f + 0.64f * y - 0.17f * height); }
tables:
    float land[4][terrain_all];
prepare:
    for (int i=0; i<4; i++) {
      float* from = tables.land[i];
      float sum = 0.0f, most = 0.0f;
      for (int j=0; j<terrain_size*terrain_size; j++) { from[j] = terrain_make(i,(float)(j % terrain_size) / (float)terrain_size,(float)(j / terrain_size) / (float)terrain_size); sum += from[j]; }
      sum /= (float)(terrain_size * terrain_size);
      for (int j=0; j<terrain_size*terrain_size; j++) { from[j] -= sum; most = fmaxf(most,fabsf(from[j])); }
      for (int j=0; j<terrain_size*terrain_size; j++) from[j] /= most;
      for (int size=terrain_size; size>8; size/=2) {                                      /* half as large, and smooth */
        static const float much[7] = { 0.015625f, 0.09375f, 0.234375f, 0.3125f, 0.234375f, 0.09375f, 0.015625f };
        float* to = from + size * size;
        for (int y=0; y<size/2; y++) for (int x=0; x<size/2; x++) {
          float value = 0.0f;
          for (int b=0; b<7; b++) for (int a=0; a<7; a++) value += much[a] * much[b] * from[((y * 2 + b - 3) & (size - 1)) * size + ((x * 2 + a - 3) & (size - 1))];
          to[y * (size / 2) + x] = value;
        }
        from = to;
      }
    }
state:
    float phase;
    float last[2];          // for taking away what is the same all the time
    float slow[2];
    float fall;
    float gain[2];
    float want[2];            // the gain moves to this one
    float follow;
    float much;             // how fast it runs
    float radius;           // the last one, and how many details there were
    float level;
    float seen_x;           // for the picture
    float seen_y;
    float seen_size;
    float turn;             // and the cosine and sine of it
    float turn_c;
    float turn_d;
    int side;
    int started;
    float path[2 * 129];    // the one that comes in, softer than it was drawn. -1 to 1
    float want_path[2 * 129];
    float length;           // how far it is around the path
    int seen, is_path;
init:
    s.fall = 1.0f - 6.2831853f * 8.0f / sr;
    s.follow = 1.0f - expf(-1.0f / (0.015f * sr));
    s.level = 1.0f;
    s.turn_c = 1.0f;
block:
    if (s.is_path) {
      float sum = 0.0f;
      for (int i=0; i<2*129; i++) s.path[i] += (s.want_path[i] - s.path[i]) * 0.1f;            // a point that is dragged doesn't click
      for (int i=0; i<128; i++) {
        const float dx = s.path[i + 1] - s.path[i], dy = (1.0f - narrow) * (s.path[130 + i] - s.path[129 + i]);
        sum += dx * dx + dy * dy;
      }
      s.length = sqrtf(128.0f * sum);                         // a long step counts more
    }
    {                                                       // how much goes up and down along the loop? it is about as loud everywhere
      const float* const lands[4] = { tables.land[0], tables.land[1], tables.land[2], tables.land[3] };
      if (!s.started) s.radius = 0.5f * size * size;
      s.side = !s.side;
      for (int side=0; side<2; side++) {
        if (s.started && (side == s.side)) continue;          // one of them each time is enough
        const float px = x + s.seen_x + (side ? 0.08f : -0.08f) * wide, py = y + s.seen_y + (side ? 0.04f : -0.04f) * wide;
        float sum = 0.0f, all = 0.0f;
        for (int i=0; i<16; i++) {
          float dx, dy;
          if (s.is_path) terrain_follow(s.path,(float)i / 16.0f + 0.01f,narrow,s.turn_c,s.turn_d,&dx,&dy);
          else terrain_orbit((float)i / 16.0f + 0.01f,loops,narrow,s.turn_c,s.turn_d,&dx,&dy);
          const float height = terrain_height(lands,land,s.level,px + dx * s.radius,py + dy * s.radius);
          sum += height;
          all += height * height;
        }
        sum /= 16.0f;
        s.want[side] = 0.22f / (sqrtf(fmaxf(all / 16.0f - sum * sum,0.0f)) + 0.02f);
        if (!s.started) s.gain[side] = s.want[side];
      }
    }
sample:
    const float* const lands[4] = { tables.land[0], tables.land[1], tables.land[2], tables.land[3] };
    const float step = fminf(fmaxf((freq + fm) / sr,-0.45f),0.45f);
    const float big = fminf(fmaxf(size + grow,0.0f),1.0f), around = s.is_path ? s.length : 6.2831853f * sqrtf(1.0f + loops * loops * (1.0f - narrow) * (1.0f - narrow));
    const float much = fabsf(step) * around * (float)terrain_size;
    s.much = s.started ? s.much + s.follow * (much - s.much) : much;                        // a pitch that jumps doesn't make the loop jump
    const float radius = terrain_radius(big,s.much), speed = radius * s.much;                  // points in each sample
    const float level = fminf(fmaxf(log2f(speed * 1.2f + 1e-9f),0.0f),(float)(terrain_levels - 1));
    float dx, dy, sound[2];
    if (turn != s.turn) { s.turn = turn; s.turn_c = cosf(6.2831853f * turn); s.turn_d = sinf(6.2831853f * turn); }
    if (values_is_new(path,&s.seen)) {
      const int was_path = s.is_path;
      s.is_path = path && (path->rows > 1);
      for (int row=0; s.is_path && (row<2); row++) {
        float* to = s.want_path + 129 * row;
        for (int i=0; i<128; i++) {                           // the same number of places, however many there are in what comes in
          const float place = (float)i / 128.0f * (float)path->size;
          const int j = (int)place, k = (j + 1 < path->size) ? j + 1 : 0;
          const float* from = path->now + row * path->size;
          to[i] = 2.0f * values_limit(from[j] + (from[k] - from[j]) * (place - (float)j)) - 1.0f;
          if (row) to[i] = -to[i];                            // up in the pad is to the back in the picture
        }
        to[128] = to[0];
      }
      if (s.is_path && !was_path) memcpy(s.path,s.want_path,sizeof(s.path));
    }
    if (s.is_path) terrain_follow(s.path,s.phase,narrow,s.turn_c,s.turn_d,&dx,&dy);
    else terrain_orbit(s.phase,loops,narrow,s.turn_c,s.turn_d,&dx,&dy);
    s.seen_x = fminf(fmaxf(move_x,-1000.0f),1000.0f);
    s.seen_y = fminf(fmaxf(move_y,-1000.0f),1000.0f);
    s.seen_size = grow;
    for (int i=0; i<2; i++) {
      const float side = (i ? 0.08f : -0.08f) * wide;
      const float height = terrain_height(lands,land,level,x + s.seen_x + side + dx * radius,y + s.seen_y + dy * radius + 0.5f * side);
      if (!s.started) s.last[i] = height;
      s.slow[i] = height - s.last[i] + s.fall * s.slow[i];
      s.last[i] = height;
      sound[i] = s.slow[i] * s.gain[i];
      s.gain[i] += s.follow * (s.want[i] - s.gain[i]);
    }
    s.started = 1;
    s.radius = radius;
    s.level = level;
    left_out = sound[0];
    right_out = sound[1];
    s.phase += step;
    s.phase -= floorf(s.phase);
    if (s.phase >= 1.0f) s.phase = 0.0f;
gfx:
    const float* const lands[4] = { tables.land[0], tables.land[1], tables.land[2], tables.land[3] };
    const float big = fminf(fmaxf(size + s.seen_size,0.0f),1.0f), radius = 0.5f * big * big;
    const float mx = x + s.seen_x, my = y + s.seen_y;
    const float w = gfx_w, h = gfx_h;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    gfx_clip(0,0,w,h);
    for (int row=0; row<=34; row++) {                         // from the back to the front, so a hill hides what is behind it
      const float far = (float)row / 34.0f;
      for (int turn_at=0; turn_at<2; turn_at++) {
        gfx_begin();
        if (!turn_at) gfx_move(-2,h + 2.0f);
        for (int i=0; i<=80; i++) {
          const float at = (float)i / 80.0f, up = terrain_screen_y(far,terrain_height(lands,land,1.5f,at,far),h);
          if (i || !turn_at) gfx_to(at * w,up); else gfx_move(at * w,up);
        }
        if (!turn_at) { gfx_to(w + 2.0f,h + 2.0f); gfx_theme(gfx_back,1.0f); gfx_fill(); }
        else { gfx_theme(gfx_accent,0.18f + 0.45f * far); gfx_width(1); gfx_stroke(); }
      }
    }
    const int is_hot = mouse_over || mouse_down;
    const float turn_c = cosf(6.2831853f * turn), turn_d = sinf(6.2831853f * turn);
    for (int pass=0; pass<2; pass++) {                        // the loop lies on the ground
      float before_x = 0.0f, before_y = 0.0f;
      gfx_begin();
      for (int i=0; i<=160; i++) {
        float dx, dy;
        if (s.is_path) terrain_follow(s.path,(float)i / 160.0f,narrow,turn_c,turn_d,&dx,&dy);
        else terrain_orbit((float)i / 160.0f,loops,narrow,turn_c,turn_d,&dx,&dy);
        float px = mx + dx * radius, py = my + dy * radius;
        px -= floorf(px);
        py -= floorf(py);
        const float up = terrain_screen_y(py,terrain_height(lands,land,1.0f,px,py),h);
        if ((i == 0) || (fabsf(px - before_x) > 0.5f) || (fabsf(py - before_y) > 0.5f)) gfx_move(px * w,up); else gfx_to(px * w,up);
        before_x = px;
        before_y = py;
      }
      gfx_theme(gfx_second,pass ? 1.0f : 0.25f);
      gfx_width(pass ? (is_hot ? 2.5f : 2.0f) : 6.0f);
      gfx_stroke();
    }
    const float cx = mx - floorf(mx), cy = my - floorf(my), up = terrain_screen_y(cy,terrain_height(lands,land,1.0f,cx,cy),h);
    gfx_theme(gfx_bright,is_hot ? 1.0f : 0.6f);
    gfx_disc(cx * w,up,3);
mouse:
    /* keep[0]: 1 = the place, 2 = the size. the others are where they would be without any limits */
    const float dx = mouse_x / gfx_w - x, dy = (mouse_y / gfx_h - 0.26f) / 0.64f - y;
    const float away = sqrtf(dx * dx + dy * dy), slow = mouse_shift ? 0.2f : 1.0f;
    if (mouse_wheel != 0.0f) size = size + mouse_wheel * 0.02f * slow;
    if (mouse_begin) {
      const float radius = 0.5f * size * size;
      mouse_keep[0] = ((radius > 0.04f) && (away > radius * 0.65f) && (away < radius + 0.08f)) ? 2.0f : 1.0f;
      mouse_keep[1] = x;
      mouse_keep[2] = y;
      mouse_keep[3] = radius;
      mouse_keep[4] = away;
    }
    else if (mouse_down && (mouse_keep[0] == 1.0f)) {
      x = mouse_keep[1] += mouse_move_x / gfx_w * slow;
      y = mouse_keep[2] += mouse_move_y / (gfx_h * 0.64f) * slow;
    }
    else if (mouse_down && (mouse_keep[0] == 2.0f)) {
      mouse_keep[3] += (away - mouse_keep[4]) * slow;
      mouse_keep[4] = away;
      size = sqrtf(fmaxf(mouse_keep[3],0.0f) * 2.0f);
    }
    if (mouse_twice) { x = 0.4f; y = 0.5f; size = 0.35f; mouse_keep[0] = 0.0f; }
