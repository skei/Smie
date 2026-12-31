# watches a picture, and says how light it is, how much moves in it, and where. connect them to anything: a picture can open a filter, and what moves can be
# the volume. the circle in the picture is where it moves

module picture_follow
group pictures
uses gfx
in picture in
in param gain = 4 min 0 max 40                         # for how much moves
in param smooth = 0.15 min 0 max 5 unit s                   # how slowly the numbers follow
out signal light                                            # 0 to 1, all of it together
out signal moves                                            # 0 when it stands still, and up to 1
out signal x                                                # 0 to 1, where most of it moves. it stays there when nothing does
out signal y
size 170 170
state:
    moving_look look;
    double sum, all, sum_x, sum_y;
    float want[4], now[4];
    int seen, at, started;
sample:
    moving_see(&s.look,in);
    if (in) {
      if (in->count != s.seen) {
        if (s.at > moving_all / 2) {
          s.want[0] = (float)(s.sum / (double)s.at);
          s.want[1] = fminf((float)(s.all / (double)s.at) * gain,1.0f);
          if (s.all > 0.002 * (double)s.at) { s.want[2] = (float)(s.sum_x / s.all); s.want[3] = (float)(s.sum_y / s.all); }
        }
        s.seen = in->count;
        s.at = 0;
        s.sum = s.all = s.sum_x = s.sum_y = 0.0;
      }
      const int last = (int)(in->part * (float)moving_all);
      for (int i=s.at; (i<last) && (i<moving_all); i++) {
        const float other = fabsf(in->now[i][moving_light] - in->before[i][moving_light]);
        s.sum += (double)in->now[i][moving_light];
        s.all += (double)other;
        s.sum_x += (double)(other * moving_x(i));
        s.sum_y += (double)(other * moving_y(i));
      }
      if (last > s.at) s.at = last;
    }
    else s.want[0] = s.want[1] = 0.0f;
    if (!s.started) { s.started = 1; for (int i=0; i<4; i++) s.now[i] = s.want[i] = (i < 2) ? 0.0f : 0.5f; }
    const float follow = fminf(1.0f / (fmaxf(smooth,0.005f) * sr),1.0f);
    for (int i=0; i<4; i++) s.now[i] += follow * (s.want[i] - s.now[i]);
    light = s.now[0];
    moves = s.now[1];
    x = s.now[2];
    y = s.now[3];
gfx:
    moving_show(gfx,&s.look,0,0,gfx_w,gfx_h);
    const float px = s.now[2] * gfx_w, py = s.now[3] * gfx_h, r = 5.0f + 25.0f * s.now[1];
    gfx_width(3.5f);
    gfx_color(0,0,0,0.5f);
    gfx_circle(px,py,r);
    gfx_width(1.5f);
    gfx_theme(gfx_bright,1.0f);
    gfx_circle(px,py,r);
    gfx_theme(gfx_accent,1.0f);
    gfx_rect(0,gfx_h - 3.0f,gfx_w * s.now[0],3.0f);
