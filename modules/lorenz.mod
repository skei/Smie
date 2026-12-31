# a wave that never repeats: a point that is thrown around between two centers, which it goes around a few times before it changes its mind.
# from Tor-Helge Skei's jesusonic script syn_lorenz (2009). x is the sound, and y and z are the other directions, for the other side or for
# turning something. slow, it is an lfo that nobody can predict

module lorenz
group sources
main speed pull rise fall
in param speed = 1 min 0.0001 max 3 scale log               # 1 is a rough tone, and 0.001 is for moving other things
in param pull = 10 min 1 max 20                             # how hard x follows y
in param rise = 28 min 0 max 60                             # under 24 it comes to rest after a while, and is silent
in param fall = 2.667 min 0.5 max 6                         # low is a deeper tone
in signal push                                              # shakes it. a little of another sound is enough
in signal faster                                            # added to speed
out signal x                                                # all of them are about -1 to 1
out signal y
out signal z
size 170 130
icon b 12 12 18 2 23 9 19 14 b 19 14 15 19 12 13 12 12 b 12 12 9 2 1 8 4 14 b 4 14 8 20 12 14 12 12
include:
    enum { lorenz_trail = 600 };
state:
    double x, y, z;
    float trail_x[lorenz_trail], trail_z[lorenz_trail];     // where it has been, for the picture
    float way;
    int at;
init:
    s.x = 1.0; s.y = 1.0; s.z = 20.0;
sample:
    const double hurry = fmin(fmax((double)(speed + faster),0.0),4.0) * 0.01 * 44100.0 / (double)sr;
    const int steps = 1 + (int)(hurry / 0.006);             // small steps, or it flies away
    const double step = hurry / (double)steps, shake = fmin(fmax((double)push,-4.0),4.0) * 20.0 * hurry;
    s.x += shake;
    for (int i=0; i<steps; i++) {
      const double a = pull * (s.y - s.x), b = s.x * (rise - s.z) - s.y, c = s.x * s.y - fall * s.z;
      const double mx = s.x + 0.5 * step * a, my = s.y + 0.5 * step * b, mz = s.z + 0.5 * step * c;     // half the way, to see where it goes from there
      s.x += step * pull * (my - mx);
      s.y += step * (mx * (rise - mz) - my);
      s.z += step * (mx * my - fall * mz);
    }
    if (!(fabs(s.x) + fabs(s.y) + fabs(s.z) < 1000.0)) { s.x = 1.0; s.y = 1.0; s.z = 20.0; }
    if (fabs(s.x) + fabs(s.y) < 1e-6) s.x = 1e-6;           // it can't get away from the middle by itself
    x = (float)(s.x / 20.0);
    y = (float)(s.y / 27.0);
    z = (float)((s.z - 25.0) / 25.0);
    s.way += (float)hurry;
    if (s.way >= 0.02f) {
      s.way = 0.0f;
      s.trail_x[s.at] = x;
      s.trail_z[s.at] = z;
      s.at = (s.at + 1) % lorenz_trail;
    }
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_clip(0,0,gfx_w,gfx_h);
    const int parts = 12, each = lorenz_trail / 12, first = s.at;
    gfx_width(1.2f);
    for (int part=0; part<parts; part++) {                  // the newest is the brightest
      gfx_theme((part == parts - 1) ? gfx_bright : gfx_accent,0.15f + 0.85f * (float)(part + 1) / (float)parts);
      gfx_begin();
      for (int i=0; i<=each; i++) {
        const int from = part * each + i;
        if (from >= lorenz_trail) break;
        const int at = (first + from) % lorenz_trail;
        const float px = gfx_w * (0.5f + 0.45f * s.trail_x[at]), py = gfx_h * (0.5f - 0.45f * s.trail_z[at]);
        if (i == 0) gfx_move(px,py);
        else gfx_to(px,py);
      }
      gfx_stroke();
    }
