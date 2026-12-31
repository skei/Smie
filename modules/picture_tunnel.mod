# you fly through a tunnel, as in the demos from the nineties. the picture that comes in is on the walls, all the way around, and without one they are
# stones. push makes it jump ahead, for a beat or an envelope. drag in it to look another way, and a double-click looks straight ahead again. connect it
# to picture_land, picture_tones or picture_filter to hear it

module picture_tunnel
group pictures
uses gfx
main speed spin twist square
icon c 12 12 10 c 12 12 5.5 c 12 12 2 m 12 2 12 6.5 m 12 17.5 12 22 m 2 12 6.5 12 m 17.5 12 22 12
in picture in                                               # what is on the walls
in param speed = 0.3 min -4 max 4                           # how fast you fly. 1 is once through the picture in a second, and below 0 is backwards
in param spin = 0.03 min -2 max 2 unit Hz                   # the tunnel turns
in param twist = 0.1 min -1 max 1                           # the walls go around like in a screw
in param square = 0 min 0 max 1                             # 0 is round, and 1 has corners
in param around = 1 min 1 max 8 face number show whole      # how many times the picture is there, all the way around
in param length = 1 min 0.25 max 4 scale log                # how long each picture is, along the tunnel
in param dark = 0.5 min 0 max 1                             # how dark it is far away
in param hue = 0.08 min 0 max 1                             # the color of the stones
in param color = 0.25 min 0 max 1                           # how much color they have. 0 is gray
in param x = 0.5                                            # where the far end is
in param y = 0.5
in signal push                                              # added to speed
in signal turn_more                                         # how far it is turned, 1 is all the way around
in signal move_x                                            # added to the place of the far end, for an lfo
in signal move_y
out picture out
size 170 170
include:
    static inline float picture_tunnel_limit(float x, float most) { return fminf(fmaxf(x,-most),most); }
tables:
    float stones[128 * 128];
prepare:
    unsigned int seed = 1995;
    float px[64], py[64], light[64];
    for (int i=0; i<64; i++) {                              // 8 x 8 stones, not quite in line, and the edges fit
      float r[3];
      for (int k=0; k<3; k++) { seed = seed * 1664525u + 1013904223u; r[k] = (float)(seed >> 8) / 16777216.0f; }
      px[i] = ((float)(i % 8) + ((i / 8) % 2) * 0.5f + 0.15f + 0.7f * r[0]) / 8.0f;
      py[i] = ((float)(i / 8) + 0.15f + 0.7f * r[1]) / 8.0f;
      light[i] = 0.55f + 0.45f * r[2];
    }
    for (int i=0; i<128*128; i++) {
      const float x = ((float)(i % 128) + 0.5f) / 128.0f, y = ((float)(i / 128) + 0.5f) / 128.0f;
      float near = 9.0f, next = 9.0f, up = 0.0f;
      int which = 0;
      for (int j=0; j<64; j++) {
        float a = x - px[j], b = y - py[j];
        a -= floorf(a + 0.5f);
        b -= floorf(b + 0.5f);
        const float away = sqrtf(a * a + b * b);
        if (away < near) { next = near; near = away; which = j; up = -(a + b); }
        else if (away < next) next = away;
      }
      const float edge = fminf((next - near) * 22.0f,1.0f);           // dark between them, and light from one side
      seed = seed * 1664525u + 1013904223u;
      tables.stones[i] = fminf(fmaxf(edge * (light[which] + 4.0f * up) + 0.08f * ((float)(seed >> 8) / 16777216.0f - 0.5f),0.03f),1.0f);
    }
state:
    moving_maker maker;
    double gone, turned;
    float now, turn, x, y;
sample:
    s.gone += (double)((speed + picture_tunnel_limit(push,100.0f)) / sr);
    s.gone -= floor(s.gone);
    s.turned += (double)(spin / sr);
    s.turned -= floor(s.turned);
    const moving_work work = moving_with(&s.maker,in,sr);
    if (work.is_new) {
      s.now = (float)s.gone;
      s.turn = (float)s.turned + picture_tunnel_limit(turn_more,1000.0f);
      s.x = fminf(fmaxf(x + picture_tunnel_limit(move_x,2.0f),0.02f),0.98f);
      s.y = fminf(fmaxf(y + picture_tunnel_limit(move_y,2.0f),0.02f),0.98f);
    }
    const float many = floorf(around + 0.5f);
    for (int i=work.first; i<work.last; i++) {
      const float a = moving_x(i) - s.x, b = moving_y(i) - s.y;
      const float circle = sqrtf(a * a + b * b), corner = fmaxf(fabsf(a),fabsf(b)), away = fmaxf(circle + square * (corner - circle),0.004f);
      const float deep = 0.22f / away;                      // the whole trick: far away is 1 divided by how near the middle it is
      const float u = many * (atan2f(b,a) / 6.2831853f + s.turn + twist * deep * 0.25f), v = deep / length + s.now;
      const float near = away / (0.03f + 0.4f * dark), light = 1.15f * near * near / (0.35f + near * near);
      float rgb[3];
      if (in) moving_rgb(in,u,v,rgb);
      else {
        const int at = ((int)(moving_part(v) * 128.0f) & 127) * 128 + ((int)(moving_part(u) * 128.0f) & 127);
        moving_hue(hue,color,tables.stones[at],rgb);
      }
      moving_set(&s.maker,i,rgb[0] * light,rgb[1] * light,rgb[2] * light);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
    if (mouse_over || mouse_down) {
      gfx_theme(gfx_bright,0.8f);
      gfx_width(1.5f);
      gfx_circle(x * gfx_w,y * gfx_h,5.0f);
    }
mouse:
    if (mouse_down) { x = fminf(fmaxf(mouse_x / gfx_w,0.0f),1.0f); y = fminf(fmaxf(mouse_y / gfx_h,0.0f),1.0f); }
    if (mouse_twice) x = y = 0.5f;
