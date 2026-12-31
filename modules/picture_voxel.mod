# you fly over a landscape, made as in the old demos: one column at a time, from the front and away, and only what sticks up behind the rest is drawn.
# there are mountains in it, or connect a picture: what is light in it is high, and it has the same colors. the edge between the mountains and the sky is a
# wave too: connect a phasor to phase, and skyline is the sound of it. drag from side to side to turn, and up and down to fly higher

module picture_voxel
group pictures
uses gfx
main speed steer high up
icon m 2 19 6 12 9 15 14 6 18 12 22 9 m 2 22 22 22 m 6 12 6 19 m 14 6 14 19 m 18 12 18 19
in picture in                                               # a landscape of your own
in param speed = 0.1 min -1 max 1                           # how fast you fly. 1 is over all of it in a second
in param steer = 0.02 min -0.5 max 0.5 unit Hz              # turns by itself. 0.5 is around in two seconds
in param turn = 0 min 0 max 1                               # the way you fly. 1 is all the way around
in param high = 0.5 min 0 max 1                             # how high the mountains are
in param up = 0.3 min 0.02 max 1                            # how high above the ground you fly
in param far = 0.5 min 0.1 max 1                            # how far you see
in param hue = 0.9 min 0 max 1                              # the color, when no picture is connected
in param colors = 0.3 min -1 max 1                          # another color on the tops
in param sky = 0.35 min 0 max 1                             # how light the sky is
in signal push                                              # added to speed, for a beat or an envelope
in signal turn_more                                         # added to turn
in signal phase                                             # 0 to 1, where in the skyline: from the left to the right, and back again
out picture out
out signal skyline                                          # how high it is there, -1 to 1
out signal ground                                           # how high the ground is under you, 0 to 1
size 170 170
include:
    enum { picture_voxel_size = 256, picture_voxel_steps = 72 };
    static inline float picture_voxel_land(const float* land, float x, float y) {
      const float px = moving_part(x) * 256.0f, py = moving_part(y) * 256.0f, a = px - floorf(px), b = py - floorf(py);
      const int x0 = (int)px & 255, y0 = ((int)py & 255) * 256, x1 = (x0 + 1) & 255, y1 = (y0 + 256) & 65535;
      const float top = land[y0 + x0] + a * (land[y0 + x1] - land[y0 + x0]), low = land[y1 + x0] + a * (land[y1 + x1] - land[y1 + x0]);
      return top + b * (low - top);
    }
    static inline float picture_voxel_limit(float x, float most) { return fminf(fmaxf(x,-most),most); }
    /* a soft curve through the points of the skyline, and at the ends it turns around */
    static inline float picture_voxel_line(const float* line, float x) {
      const int at = (x < 126.0f) ? (int)x : 126;
      const float a = x - (float)at, p0 = line[(at > 0) ? at - 1 : 1], p1 = line[at], p2 = line[at + 1], p3 = line[(at < 126) ? at + 2 : 126];
      return p1 + 0.5f * a * (p2 - p0 + a * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + a * (3.0f * (p1 - p2) + p3 - p0)));
    }
tables:
    float land[256 * 256];
prepare:
    unsigned int seed = 1997;
    float* land = tables.land;
    const int all = 255;
    land[0] = 0.5f;
    for (int step=256; step>1; step/=2) {                   // the middle between the corners, a little up or down, and smaller and smaller
      const int half = step / 2;
      const float much = 1.3f * powf((float)step / 256.0f,0.85f);
      for (int y=0; y<256; y+=step) for (int x=0; x<256; x+=step) {
        const int x2 = (x + step) & all, y2 = (y + step) & all;
        const float a = land[y * 256 + x], b = land[y * 256 + x2], c = land[y2 * 256 + x];
        const float d = land[y2 * 256 + x2];
        float r[3];
        for (int k=0; k<3; k++) { seed = seed * 1664525u + 1013904223u; r[k] = ((float)(seed >> 8) / 16777216.0f - 0.5f) * much; }
        land[y * 256 + x + half] = 0.5f * (a + b) + r[0];
        land[(y + half) * 256 + x] = 0.5f * (a + c) + r[1];
        land[(y + half) * 256 + x + half] = 0.25f * (a + b + c + d) + r[2];
      }
    }
    for (int pass=0; pass<2; pass++) for (int i=0; i<65536; i++) {
      const int x = i & all, y = i & 65280, l = y + ((x - 1) & all), r = y + ((x + 1) & all), t = ((y - 256) & 65280) + x, b = ((y + 256) & 65280) + x;
      land[i] = 0.2f * (land[i] + land[l] + land[r] + land[t] + land[b]);
    }
    float least = 9.0f, most = -9.0f;
    for (int i=0; i<65536; i++) { least = fminf(least,land[i]); most = fmaxf(most,land[i]); }
    for (int i=0; i<65536; i++) land[i] = (land[i] - least) / (most - least);
state:
    moving_maker maker;
    double x, y, turned;
    float seen_x, seen_y, c, d, eye, below, slow_below;     // for all of one picture
    float rgb[3], top;                                      // for one column
    int step, started;
    float phase;
    float line[3][128];                                     // the skylines, as the pictures in the maker
init:
    s.x = 0.5;
    s.y = 0.5;
sample:
    const float way = 6.2831853f * (turn + (float)s.turned + picture_voxel_limit(turn_more,1000.0f));
    s.turned += (double)(steer / sr);
    s.turned -= floor(s.turned);
    const moving_work work = moving_with(&s.maker,in,sr);
    if (work.is_new) {
      s.c = cosf(way);
      s.d = sinf(way);
      s.seen_x = (float)s.x;
      s.seen_y = (float)s.y;
      s.below = in ? moving_read(in,moving_light,s.seen_x,s.seen_y) : picture_voxel_land(tables.land,s.seen_x,s.seen_y);
      if (!s.started) { s.eye = s.below; s.started = 1; }
      s.eye += (s.below - s.eye) * ((s.below > s.eye) ? 0.2f : 0.08f);             // up fast, and down slowly
    }
    const double fly = (double)((speed + picture_voxel_limit(push,100.0f)) / sr);
    s.x += fly * (double)s.c;
    s.y += fly * (double)s.d;
    s.x -= floor(s.x);
    s.y -= floor(s.y);
    const float mountains = 0.3f * high, eye = fmaxf(s.eye * mountains + 0.25f * up * up + 0.004f,s.below * mountains + 0.004f);
    float haze[3];
    moving_hue(hue + 0.5f * colors,0.5f,sky,haze);
    for (int i=work.first; i<work.last; i++) {              // from the bottom of each column and up, and then the next column
      const int column = i / 128, row = 127 - i % 128;
      const float side = ((float)column + 0.5f) / 64.0f - 1.0f, at = ((float)row + 0.5f) / 128.0f;
      if (row == 127) { s.step = 0; s.top = 1.0f; s.rgb[0] = s.rgb[1] = s.rgb[2] = 0.0f; }
      while ((s.top > at) && (s.step < picture_voxel_steps)) {
        const float part = (float)(s.step + 1) / (float)picture_voxel_steps, away = 0.004f + far * 0.5f * part * part;
        const float px = s.seen_x + away * (s.c - 0.8f * side * s.d), py = s.seen_y + away * (s.d + 0.8f * side * s.c);
        const moving_four four = moving_around(px,py);
        const float height = in ? moving_sum(in->now,&four,moving_light) : picture_voxel_land(tables.land,px,py);
        const float up_to = 0.4f + 0.6f * (eye - height * mountains) / away;
        if (up_to < s.top) {
          const float beside = in ? moving_read(in,moving_light,px + 0.012f,py - 0.008f) : picture_voxel_land(tables.land,px + 0.012f,py - 0.008f);
          const float slope = picture_voxel_limit((height - beside) * 6.0f,0.6f), fog = part * part * part;           // the sun is at one side
          if (in) for (int k=0; k<3; k++) s.rgb[k] = moving_sum(in->now,&four,k) * (1.0f + slope);
          else moving_hue(hue + colors * (height - 0.3f),0.85f - 0.75f * height * height,(0.15f + 0.95f * height) * (1.0f + slope),s.rgb);
          for (int k=0; k<3; k++) s.rgb[k] += (haze[k] - s.rgb[k]) * fog;
          s.top = up_to;
        }
        s.step++;
      }
      const float* rgb = (s.top <= at) ? s.rgb : haze;
      const float light = (s.top <= at) ? 1.0f : 0.25f + 0.75f * fminf(at / 0.45f,1.0f);          // the sky is darker at the top
      moving_set(&s.maker,row * 128 + column,rgb[0] * light,rgb[1] * light,rgb[2] * light);
      if (row == 0) s.line[s.maker.which][column] = 1.0f - fminf(fmaxf(s.top,0.0f),1.0f);
      if (i == moving_all - 1) {                            // the wave goes as much up as down, and is about as loud everywhere
        float* line = s.line[s.maker.which];
        float sum = 0.0f, most = 0.0f;
        for (int k=0; k<128; k++) sum += line[k] / 128.0f;
        for (int k=0; k<128; k++) most = fmaxf(most,fabsf(line[k] - sum));
        for (int k=0; k<128; k++) line[k] = (line[k] - sum) * 0.9f / (most + 0.03f);
      }
    }
    const moving_picture* made = moving_end(&s.maker);
    const float* old_line = s.line[(s.maker.which + 1) % 3];
    const float* new_line = s.line[(s.maker.which + 2) % 3];
    const float now = moving_part(phase), gone = now - s.phase - floorf(now - s.phase + 0.5f);      // how far since the last sample
    const int many = (int)fminf(1.0f + fabsf(gone) * 160.0f,12.0f);
    float sum = 0.0f;
    for (int i=0; i<many; i++) {                            // high notes jump over many points, so they get all of them, and not one here and there
      const float where = 127.0f * (1.0f - fabsf(2.0f * moving_part(now - gone * (float)i / (float)many) - 1.0f)), old = picture_voxel_line(old_line,where);
      sum += old + (picture_voxel_line(new_line,where) - old) * made->part;
    }
    s.phase = now;
    skyline = sum / (float)many;
    s.slow_below += (s.below - s.slow_below) * fminf(20.0f / sr,1.0f);
    ground = s.slow_below;
    out = made;
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
mouse:
    if (mouse_down) {
      turn += 0.25f * mouse_move_x / gfx_w;
      turn -= floorf(turn);
      up = fminf(fmaxf(up - mouse_move_y / gfx_h,0.02f),1.0f);
    }
    if (mouse_twice) { turn = 0.0f; up = 0.3f; }
