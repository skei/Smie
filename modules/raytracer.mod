# three shiny balls that go around above a floor, with shadows and reflections: every point in the picture is a ray of light that is followed.
# from Tor-Helge Skei's jesusonic script gfx_raytracer (2009). drag in the picture to walk around them, and use the wheel to come closer.
# connect a beat or an envelope to jump and grow. out is the same picture on a wire, for picture_land, picture_tones and the others

module raytracer
group pictures
uses gfx
main speed size mirror hue paint
in param speed = 0.25 min -4 max 4 unit Hz                  # how fast the balls go around
in param size = 0.7 min 0.1 max 1.2                         # how large they are
in param mirror = 0.5 min 0 max 1                           # how much they reflect
in param hue = 0 min 0 max 1                                # their colors
in param ambient = 0.1 min 0 max 1                          # the light in the shadows
in param sun = 0.35 min 0 max 1                             # where the light comes from. 1 is all the way around
in param sky = 0.3 min 0 max 1                              # how light it is where there is nothing
in param turn = 0 min 0 max 1                               # where you stand
in param tilt = 0.05 min 0 max 0.2
in param away = 3 min 2 max 8
in param paint = 0 min 0 max 1                              # 0 is sharp. more is dabs of color that lie over the old ones, like a cartoon
in signal jump                                              # lifts the balls
in signal grow                                              # added to the size
out picture out
size 220 160
icon c 9 14 5 c 17 9 4 m 2 21 22 21
include:
    typedef struct { float x, y, z, radius, red, green, blue, mirror; } raytracer_ball;
    typedef struct { raytracer_ball balls[4]; float sun_x, sun_y, sun_z, ambient, sky, eye_x, eye_y, eye_z, turn_c, turn_d, tilt_c, tilt_d; } raytracer_room;
    /* y is up, and the floor is the top of a very large ball */
    static raytracer_room raytracer_make(float time, float size, float jump, float mirror, float hue, float ambient, float sun, float sky, float turn, float tilt, float away) {
      const float pi2 = 6.2831853f;
      raytracer_room r;
      for (int i=0; i<3; i++) {
        const float a = pi2 * (time + (float)i / 3.0f), up = 0.12f + 0.12f * sinf(pi2 * (2.0f * time + (float)i / 3.0f));
        const raytracer_ball ball = { sinf(a), size + up + jump, cosf(a), size, gfx_hue_part(hue + (float)i / 3.0f,0.85f,1.0f,0), gfx_hue_part(hue + (float)i / 3.0f,0.85f,1.0f,1), gfx_hue_part(hue + (float)i / 3.0f,0.85f,1.0f,2), mirror };
        r.balls[i] = ball;
      }
      const raytracer_ball floor_ball = { 0.0f, -20.0f, 0.0f, 20.0f, 0.75f, 0.75f, 0.78f, mirror * 0.6f };
      r.balls[3] = floor_ball;
      r.sun_x = cosf(pi2 * sun) * 0.64f;
      r.sun_z = sinf(pi2 * sun) * 0.64f;
      r.sun_y = 0.768f;
      r.ambient = ambient;
      r.sky = sky;
      r.turn_c = cosf(pi2 * turn); r.turn_d = sinf(pi2 * turn);
      r.tilt_c = cosf(pi2 * tilt); r.tilt_d = sinf(pi2 * tilt);
      r.eye_x = -away * r.tilt_c * r.turn_d;
      r.eye_y = 0.8f + away * r.tilt_d;
      r.eye_z = -away * r.tilt_c * r.turn_c;
      return r;
    }
    /* the first ball the ray meets, or -1. skip is the one it starts on. the ray has the length 1 */
    static inline int raytracer_hit(const raytracer_room* r, int skip, float x, float y, float z, float dx, float dy, float dz, float* far) {
      int which = -1;
      *far = 1e9f;
      for (int i=0; i<4; i++) {
        if (i == skip) continue;
        const raytracer_ball* b = &r->balls[i];
        const float cx = b->x - x, cy = b->y - y, cz = b->z - z, t = cx * dx + cy * dy + cz * dz;
        if (t < 0.0f) continue;
        const float tt = b->radius * b->radius - (cx * cx + cy * cy + cz * cz) + t * t;
        if (tt < 0.0f) continue;
        const float at = t - sqrtf(tt);
        if (at < *far) { *far = at; which = i; }
      }
      return which;
    }
    /* px and py are -1 to 1, with y up */
    static void raytracer_look(const raytracer_room* r, float px, float py, float* rgb) {
      const float less = 1.0f / sqrtf(px * px + py * py + 2.25f), vx = px * less, vy = py * less, vz = 1.5f * less;
      const float ty = vy * r->tilt_c - vz * r->tilt_d, tz = vz * r->tilt_c + vy * r->tilt_d;
      float x = r->eye_x, y = r->eye_y, z = r->eye_z, dx = vx * r->turn_c + tz * r->turn_d, dy = ty, dz = tz * r->turn_c - vx * r->turn_d, much = 1.0f;
      int from = -1;
      rgb[0] = rgb[1] = rgb[2] = 0.0f;
      for (int bounce=0; bounce<3; bounce++) {
        float far, unused;
        const int hit = raytracer_hit(r,from,x,y,z,dx,dy,dz,&far);
        if (hit < 0) {                                      // the sky
          const float up = r->sky * much * (0.35f + 0.65f * (1.0f - fabsf(dy)));
          rgb[0] += up * 0.45f; rgb[1] += up * 0.65f; rgb[2] += up;
          return;
        }
        const raytracer_ball* b = &r->balls[hit];
        x += dx * far; y += dy * far; z += dz * far;
        const float nx = (x - b->x) / b->radius, ny = (y - b->y) / b->radius, nz = (z - b->z) / b->radius;
        float light = nx * r->sun_x + ny * r->sun_y + nz * r->sun_z;
        if ((light > 0.0f) && (raytracer_hit(r,hit,x,y,z,r->sun_x,r->sun_y,r->sun_z,&unused) >= 0)) light *= 0.3f;
        light = much * fmaxf(light,r->ambient);
        rgb[0] += b->red * light; rgb[1] += b->green * light; rgb[2] += b->blue * light;
        much *= b->mirror;
        if (much < 0.02f) return;
        const float back = 2.0f * (dx * nx + dy * ny + dz * nz);
        dx -= nx * back; dy -= ny * back; dz -= nz * back;
        from = hit;
      }
    }
    /* a painted picture is so much wider, because the window isn't square. then it is as large there as the sharp one */
    static const float raytracer_wide = 1.375f;
    /* a number from 0 to 1 for a dab in a picture, always the same */
    static inline float raytracer_dice(int x, int y, int count) {
      uint32_t a = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)count * 2246822519u;
      a = (a ^ (a >> 13)) * 1274126177u;
      return (float)((a ^ (a >> 16)) & 0xffffff) / 16777216.0f;
    }
state:
    moving_maker maker;
    raytracer_room room;    // what the picture on the wire is made of
    double time;
    float jump, grow;
sample:
    s.time += (double)(speed / sr);
    s.time -= floor(s.time);
    s.jump = fminf(fmaxf(jump,0.0f),3.0f);
    s.grow = fminf(fmaxf(grow,-1.0f),1.0f);
    if (wired_out || (paint > 0.0f)) {
      const moving_work work = moving_begin(&s.maker,sr,15.0f);
      if (work.is_new) s.room = raytracer_make((float)s.time,fminf(fmaxf(size + s.grow,0.05f),1.5f),s.jump,mirror,hue,ambient,sun,sky,turn,tilt,away);
      const float wide = 1.5f + 4.5f * paint, move_x = raytracer_dice(1,0,s.maker.count) * wide, move_y = raytracer_dice(0,1,s.maker.count) * wide;     // the dabs
      for (int i=work.first; i<work.last; i++) {
        float rgb[3], x = moving_x(i), y = moving_y(i);
        if (paint > 0.0f) {
          const float* old = s.maker.points[(s.maker.which + 2) % 3][i];
          const float px = (x * (float)moving_size + move_x) / wide, py = (y * (float)moving_size + move_y) / wide;
          const float from_x = px - floorf(px) - 0.5f, from_y = py - floorf(py) - 0.5f;
          const int is_new = (raytracer_dice((int)px,(int)py,s.maker.count) > 0.5f * paint) && (from_x * from_x + from_y * from_y < 0.36f);
          if (!is_new) { moving_set(&s.maker,i,old[0],old[1],old[2]); continue; }                   // the old color shows between the dabs
          x = ((floorf(px) + 0.5f) * wide - move_x) / (float)moving_size;
          y = ((floorf(py) + 0.5f) * wide - move_y) / (float)moving_size;
          raytracer_look(&s.room,(x * 2.0f - 1.0f) * raytracer_wide,(1.0f - y * 2.0f) * raytracer_wide,rgb);
          for (int c=0; c<3; c++) rgb[c] = old[c] + (fminf(rgb[c],1.0f) - old[c]) * (1.0f - 0.35f * paint);
        }
        else raytracer_look(&s.room,x * 2.0f - 1.0f,1.0f - y * 2.0f,rgb);
        moving_set(&s.maker,i,rgb[0],rgb[1],rgb[2]);
      }
      out = moving_end(&s.maker);
    }
gfx:
    unsigned int pixels[240 * 240];
    const float most = 200.0f / fmaxf(gfx_w,gfx_h), less = (most < 1.0f) ? most : 1.0f;      // no more than 200 points across
    const int across = (int)fmaxf(gfx_w * less,2.0f), down = (int)fmaxf(gfx_h * less,2.0f);
    const float wide = (gfx_w > gfx_h) ? gfx_w / gfx_h : 1.0f, high = (gfx_w > gfx_h) ? 1.0f : gfx_h / gfx_w;
    if (paint > 0.0f) {                                     // the one that is painted for the wire
      const float all = fmaxf(raytracer_wide,fmaxf(wide,high)), part_x = wide / all, part_y = high / all;
      for (int y=0; y<down; y++) for (int x=0; x<across; x++) {
        float rgb[3];
        moving_last(&s.maker,0.5f + (((float)x + 0.5f) / (float)across - 0.5f) * part_x,0.5f + (((float)y + 0.5f) / (float)down - 0.5f) * part_y,rgb);
        pixels[y * across + x] = gfx_pixel(rgb[0],rgb[1],rgb[2],1.0f);
      }
      gfx_pixels(pixels,across,down,0,0,gfx_w,gfx_h,1);
      return;
    }
    const raytracer_room room = raytracer_make((float)s.time,fminf(fmaxf(size + s.grow,0.05f),1.5f),s.jump,mirror,hue,ambient,sun,sky,turn,tilt,away);
    for (int y=0; y<down; y++) for (int x=0; x<across; x++) {
      float rgb[3];
      raytracer_look(&room,(((float)x + 0.5f) / (float)across * 2.0f - 1.0f) * wide,(1.0f - ((float)y + 0.5f) / (float)down * 2.0f) * high,rgb);
      pixels[y * across + x] = gfx_pixel(gfx_limit(rgb[0],0.0f,1.0f),gfx_limit(rgb[1],0.0f,1.0f),gfx_limit(rgb[2],0.0f,1.0f),1.0f);
    }
    gfx_pixels(pixels,across,down,0,0,gfx_w,gfx_h,1);
mouse:
    if (mouse_wheel != 0.0f) away = away - mouse_wheel * 0.25f;
    if (mouse_down) {
      const float around = turn + mouse_move_x / gfx_w * 0.5f;
      turn = around - floorf(around);
      tilt = tilt + mouse_move_y / gfx_h * 0.15f;
    }
    if (mouse_twice) { turn = 0.0f; tilt = 0.05f; away = 3.0f; }
