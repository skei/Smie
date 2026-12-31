# the sound draws a picture, for a wire. left moves the pen from side to side, and right moves it up and down, so a stereo sound becomes figures. with only one
# of them it is a wave. what was drawn before fades away. connect it to picture_echo, and the sound grows

module picture_draw
group pictures
uses gfx
main kind size fade hue
in signal left
in signal right
in param kind = 0 min 0 max 2 show figure/wave/circle       # wave: from the left to the right again and again. circle: the wave is around a ring
in param size = 0.8 min 0 max 4 smooth 0.02                 # how large the movements are
in param fade = 0.15 min 0.01 max 5 unit s scale log        # how long the light is there
in param light = 0.5 min 0 max 1
in param hue = 0.45 min 0 max 1                             # the color
in param colors = 0.2 min 0 max 1                           # how much the color changes with how loud it is
in param freq = 55 min 0.1 max 2000 unit Hz scale log       # how many times the pen goes across, or around. the frequency of a note makes it stand still
out picture out
size 170 170
state:
    moving_maker maker;
    float canvas[moving_all][3];
    float phase, loud, keep;
    float x, y;
    int started;
sample:
    const int what = (int)(kind + 0.5f);
    const float l = fminf(fmaxf(left * size,-8.0f),8.0f), r = fminf(fmaxf(right * size,-8.0f),8.0f), one = wired_left ? (wired_right ? 0.5f * (l + r) : l) : r;
    s.phase += freq / sr;
    s.phase -= floorf(s.phase);
    s.loud += (fabsf(one) - s.loud) * fminf(20.0f / sr,1.0f);
    float px = 0.5f + 0.5f * l, py = 0.5f - 0.5f * r;
    if (what == 1) { px = s.phase; py = 0.5f - 0.5f * one; }
    if (what == 2) {
      const float far = fmaxf(0.27f + 0.23f * one,0.0f);
      px = 0.5f + far * sinf(6.2831853f * s.phase);
      py = 0.5f - far * cosf(6.2831853f * s.phase);
    }
    if (!s.started || (fabsf(px - s.x) > 0.5f)) { s.x = px; s.y = py; s.started = 1; }

    /* a line from where the pen was, with the same light for the same time */

    const float dx = (px - s.x) * (float)moving_size, dy = (py - s.y) * (float)moving_size;
    const int steps = 1 + (int)fminf(sqrtf(dx * dx + dy * dy),15.0f);
    float rgb[3];
    moving_hue(hue + colors * s.loud,0.8f,1.0f,rgb);
    const float much = light * light * 40000.0f / (sr * (float)steps) * (0.3f + 0.7f * fminf(sqrtf(dx * dx + dy * dy),4.0f));
    for (int i=1; i<=steps; i++) {
      const float part = (float)i / (float)steps, x = s.x + (px - s.x) * part, y = s.y + (py - s.y) * part;
      if ((x < 0.01f) || (x > 0.99f) || (y < 0.01f) || (y > 0.99f)) continue;
      const moving_four four = moving_around(x,y);
      for (int j=0; j<4; j++) for (int k=0; k<3; k++) s.canvas[four.at[j]][k] += rgb[k] * four.much[j] * much;
    }
    s.x = px;
    s.y = py;

    const moving_work work = moving_begin(&s.maker,sr,30.0f);
    if (work.is_new) s.keep = expf(-1.0f / (30.0f * 0.4f * fade));
    for (int i=work.first; i<work.last; i++) {
      float* c = s.canvas[i];
      moving_set(&s.maker,i,1.0f - 1.0f / (1.0f + c[0]),1.0f - 1.0f / (1.0f + c[1]),1.0f - 1.0f / (1.0f + c[2]));        // much light is soft at the top
      for (int k=0; k<3; k++) c[k] = (c[k] > 1e-5f) ? fminf(c[k],20.0f) * s.keep : 0.0f;
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
