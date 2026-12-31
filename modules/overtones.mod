# draw a sound: each bar is how loud one of its overtones is. the first is the tone itself, the second is an octave up, and so on. only the first is a
# sine, every second one is hollow like a clarinet, and high ones without the first are thin and glassy. never any aliasing. shift takes them away

module overtones
group sources
uses gfx widgets
main freq bright
values bar 32 = 0 min 0 max 1
values made 1 = 0 min 0 max 1                                  # 0: nobody has drawn yet, and it is as it begins
in param freq = 110 min 20 max 10000 unit Hz scale log
in param bright = 0 min -24 max 24 unit dB                     # how much louder or softer each octave up is. an envelope or an lfo fits here
in param odd = 1 min 0 max 2                                   # how loud the 2nd, 4th, 6th and so on are. 0 is hollow
in param stretch = 0 min 0 max 1                               # the overtones are further apart, like in a piano or a bell
in signal fm                                                   # added to the frequency, in Hz
in values loud like bars                                       # used instead of the bars, if something is connected: other bars, or a sound through spectrum_values
out signal out
size 320 120
include:
    static float overtones_get(const float* bar, float made, int i) { return (made > 0.5f) ? bar[i] : (i < 12) ? 1.0f / (float)(i + 1) : 0.0f; }
state:
    float phase[32];
    float loud[32];                                            // these follow the bars in some ms, so they don't click
    float want[32];
    float ratio[32];
    float speed;
    int started;
    float heard[32];                                           // what comes in
    int seen;
init:
    s.speed = 1.0f - expf(-1.0f / (0.004f * sr));
block:
    float sum = 0.0f;
    for (int i=0; i<32; i++) {
      const float n = (float)(i + 1), up = log2f(n);
      s.ratio[i] = n * sqrtf(1.0f + stretch * stretch * 0.05f * (n * n - 1.0f));
      const float x = (wired_loud ? values_limit(s.heard[i]) : overtones_get(bar,made[0],i)) * powf(10.0f,bright * up * 0.05f) * ((i & 1) ? odd : 1.0f);
      const float room = widget_limit((0.47f - freq * s.ratio[i] / sr) * 25.0f);  // the ones there is no room for fade away
      s.want[i] = x * x * room;                                // the lower half of the picture is softer than it looks, so it is easy to draw what is weak
      sum += s.want[i] * s.want[i];
    }
    const float even = (sum > 1e-12f) ? 0.5f / (wired_loud ? fmaxf(sqrtf(sum),1.0f) : sqrtf(sum)) : 0.0f;        // as loud with all as with one. but what comes in can be silent
    for (int i=0; i<32; i++) {
      s.want[i] *= even;
      if (!s.started) s.loud[i] = s.want[i];
    }
    s.started = 1;
sample:
    if (values_is_new(loud,&s.seen)) {
      for (int i=0; i<32; i++) s.heard[i] = (loud && (i < loud->size)) ? loud->now[i] : 0.0f;
    }
    const float base = (freq + fm) / sr;
    out = 0.0f;
    for (int i=0; i<32; i++) {
      s.loud[i] += s.speed * (s.want[i] - s.loud[i]);
      s.phase[i] += base * s.ratio[i];
      s.phase[i] -= floorf(s.phase[i]);
      if (s.loud[i] > 1e-6f) out += s.loud[i] * sinf(6.2831853f * s.phase[i]);
    }
gfx:
    float list[32];
    for (int i=0; i<32; i++) list[i] = wired_loud ? values_limit(s.heard[i]) : overtones_get(bar,made[0],i);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    widget_bars_draw(gfx,list,32,0,0,1,32,-1,0,0,gfx_w,gfx_h);
    if (mouse_over || mouse_down) {
      const int at = widget_bars_at(32,mouse_x,0,gfx_w);
      char text[48];
      snprintf(text,sizeof(text),"%i: %.0f Hz",at + 1,freq * (float)(at + 1));
      widget_text(gfx,(at < 16) ? gfx_w : 0,12,gfx_w,text);
    }
mouse:
    if (mouse_begin && (made[0] < 0.5f)) {
      for (int i=0; i<32; i++) bar[i] = overtones_get(bar,0.0f,i);
      made[0] = 1.0f;
    }
    widget_bars_mouse(bar,32,0,0,1,0,0,mouse,0,0,gfx_w,gfx_h);
