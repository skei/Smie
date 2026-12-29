# a skin, like on a drum: a net of 784 points that pull at each other. hit it with the gate, or put a sound in. click in the picture to hit it there, and drag to choose where.
# in a loop with bow it is something else: from here to string in bow, and from bow to in. after the mesh in the Synthesis ToolKit

module skin
group physical
main ring bright hard
tail ring
in signal gate
in signal in                                                # pushes the skin at the same place
in param freq = 110 min 20 max 600 unit Hz scale log        # the lowest tone
in param x = 0.35                                           # where it is hit
in param y = 0.4
in param shape = 1 min 1 max 6 scale log                    # 1 is square, more is long and narrow
in param ring = 1.5 min 0.05 max 20 unit s scale log        # until the lowest tone is 60 dB softer
in param bright = 0.5                                       # how long the high tones are heard
in param hard = 0.6                                         # a hand or a stick
in param bend = 0.2                                         # the tone is higher while it moves a lot
in param hit = 1
values tap 1 = 0                                            # changes each time somebody clicks in the picture
out signal out
size 150 150
include:
enum { skin_size = 28, skin_wide = 32, skin_all = 32 * 30 };           /* 28 x 28 points, and an edge that doesn't move */

/* the points in one step. each is pulled by the four beside it, and "slow" says how much of the movement is lost. */

__attribute__((optimize("O3"))) static void skin_step(float* next, const float* now, const float* before, float pull_x, float pull_y, float lose, float slow) {
  const float px = pull_x + slow * pull_x, py = pull_y + slow * pull_y;
  const float bx = slow * pull_x, by = slow * pull_y;
  const float middle_now = 2.0f - lose - 2.0f * (px + py);
  const float middle_before = 1.0f - lose - 2.0f * (bx + by);
  for (int j=1; j<=skin_size; j++) {
    float* restrict n = next + j * skin_wide;
    const float* a = now + j * skin_wide;
    const float* b = before + j * skin_wide;
    for (int i=1; i<=skin_size; i++) {
      n[i] = middle_now * a[i] + px * (a[i - 1] + a[i + 1]) + py * (a[i - skin_wide] + a[i + skin_wide])
           - middle_before * b[i] - bx * (b[i - 1] + b[i + 1]) - by * (b[i - skin_wide] + b[i + skin_wide]);
    }
  }
}

/* what is between four points, and a push on them */

static inline float skin_read(const float* p, float x, float y) {
  int i = (int)x, j = (int)y;
  float a = x - (float)i, b = y - (float)j;
  p += j * skin_wide + i;
  return (1.0f - b) * ((1.0f - a) * p[0] + a * p[1]) + b * ((1.0f - a) * p[skin_wide] + a * p[skin_wide + 1]);
}

static inline void skin_push(float* p, float x, float y, float push) {
  int i = (int)x, j = (int)y;
  float a = x - (float)i, b = y - (float)j;
  p += j * skin_wide + i;
  p[0] += push * (1.0f - a) * (1.0f - b);
  p[1] += push * a * (1.0f - b);
  p[skin_wide] += push * (1.0f - a) * b;
  p[skin_wide + 1] += push * a * b;
}

static inline float skin_high(float shape) { return 0.25f + 0.75f / shape; }           /* of the picture */
state:
    float net[3][skin_all];                                 // now, before, and the one that is being made
    int now;
    float pull, lose, slow;
    float share;                                            // how much of the pull is along the long side
    float at_x, at_y;
    float left, length;                                     // of the hit, in samples
    float tension, loud;
    float gain;
    int was_open, was_tap, begun;
block:
    const float small = 0.0029313f;                         // sin(pi / 58) squared: how much the lowest tone bends the net
    float want = sinf(3.14159265f * fminf(freq / sr,0.2f));
    s.pull = fminf(want * want / small,0.7f);               // both directions together
    s.share = 1.0f / (1.0f + shape * shape);
    float bends = 4.0f * s.pull * small;
    float all = 1.0f - powf(0.001f,2.0f / (ring * sr));
    float high = 0.6f * (1.0f - bright) * (1.0f - bright) + 0.0002f;
    s.slow = fminf(all * high / bends,0.12f / s.pull);
    s.lose = all - s.slow * bends;
    s.gain = 60.0f * 48000.0f / sr;
    s.length = fmaxf(0.006f * powf(0.03f,hard) * sr,1.0f);
    if (!s.begun) { s.at_x = x; s.at_y = y; s.was_tap = (tap[0] > 0.5f); s.begun = 1; }
early:
    float pull = fminf(s.pull * (1.0f + s.tension),0.7f);
    float lose = fminf(s.lose + 5000.0f / sr * fmaxf(s.loud - 0.5f,0.0f),0.05f);             // it can't move too much, so it isn't too loud in a loop
    int next = (s.now + 1) % 3, before = (s.now + 2) % 3;
    skin_step(s.net[next],s.net[s.now],s.net[before],pull * s.share,pull * (1.0f - s.share),lose,fminf(s.slow,0.12f / pull));
    out = skin_read(s.net[next],12.3f,18.6f) - skin_read(s.net[s.now],12.3f,18.6f);        // how fast it moves, not where it is
    s.now = next;
    s.loud += (out * out - s.loud) * fminf(60.0f / sr,1.0f);
    s.tension = fminf(6.0f * bend * s.loud,1.0f);
sample:
    s.at_x += (x - s.at_x) * fminf(200.0f / sr,1.0f);
    s.at_y += (y - s.at_y) * fminf(200.0f / sr,1.0f);
    int tapped = (tap[0] > 0.5f);
    if (((gate > 0.5f) && !s.was_open) || (tapped != s.was_tap)) { s.left = s.length; s.at_x = x; s.at_y = y; }
    s.was_open = (gate > 0.5f);
    s.was_tap = tapped;
    float push = 0.05f * fminf(fmaxf(in,-4.0f),4.0f);
    if (s.left > 0.0f) {
      push += hit * (1.7f - hard) * (1.0f - cosf(6.2831853f * (s.left - 0.5f) / s.length)) * sr / (48000.0f * s.length);
      s.left -= 1.0f;
    }
    skin_push(s.net[s.now],1.0f + 27.0f * s.at_x,1.0f + 27.0f * s.at_y,s.gain * push);
gfx:
    const float high = gfx_h * skin_high(shape), top = 0.5f * (gfx_h - high);
    const float* net = s.net[s.now];
    const float scale = 0.25f * gfx_h * fminf(freq * 6.2831853f / sr,1.0f);
    gfx_theme(gfx_dim,0.3f);
    gfx_rect(0,top,gfx_w,high);
    gfx_width(1);
    for (int j=0; j<=29; j+=2) {
      gfx_theme(gfx_accent,0.9f);
      gfx_begin();
      for (int i=0; i<=29; i++) {
        float up = fminf(fmaxf(net[j * skin_wide + i] * scale,-0.2f * gfx_h),0.2f * gfx_h);
        float px = gfx_w * (float)i / 29.0f, py = top + high * (float)j / 29.0f - up;
        if (i == 0) gfx_move(px,py); else gfx_to(px,py);
      }
      gfx_stroke();
    }
    gfx_theme(gfx_second,1.0f);
    gfx_disc(gfx_w * (1.0f + 27.0f * x) / 29.0f,top + high * (1.0f + 27.0f * y) / 29.0f,4);
mouse:
    const float high = gfx_h * skin_high(shape), top = 0.5f * (gfx_h - high);
    if (mouse_down) {
      x = fminf(fmaxf((mouse_x / gfx_w * 29.0f - 1.0f) / 27.0f,0.0f),1.0f);
      y = fminf(fmaxf(((mouse_y - top) / high * 29.0f - 1.0f) / 27.0f,0.0f),1.0f);
      if (mouse_begin) tap[0] = 1.0f - tap[0];
    }
