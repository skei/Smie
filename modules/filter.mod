# takes away the high, or the low, part of the sound. a state variable filter, 12 dB per octave
# (topology-preserving, stays stable up to nyquist). drag the dot in the picture: sideways is the cutoff, and up is the resonance.
# the strong line is low, and the weak ones are band and high. behind them is the sound from low

module filter
group filters
uses filter_look
in signal in
in param cutoff = 1000 min 20 max 18000 unit Hz scale log
in param resonance = 0.3 min 0 max 0.98
in signal mod             # added to the cutoff, in Hz
out signal low
out signal band
out signal high
size 240 100 new
state:
    float ic1;
    float ic2;
    float smooth;    // follows the cutoff in about 5 ms, so it doesn't click
    float speed;
    int started;
    float now;       // the cutoff with mod, for the picture
    analyzer_past past;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.smooth = cutoff; s.started = 1; }
sample:
      float f;
      float g, k, a1, v1, v2, v3;
      s.smooth += s.speed * (cutoff - s.smooth);
      f = s.smooth + mod;
      if (f < 10.0f) f = 10.0f;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      k = 2.0f - 2.0f * resonance;
      a1 = 1.0f / (1.0f + g * (g + k));
      v3 = in - s.ic2;
      v1 = a1 * (s.ic1 + g * v3);
      v2 = s.ic2 + g * v1;
      s.ic1 = 2.0f * v1 - s.ic1;
      s.ic2 = 2.0f * v2 - s.ic2;
      low = v2;
      band = v1;
      high = in - k * v1 - v2;
      s.now = f;
      analyzer_add(&s.past,v2);
gfx:
    const float k = 2.0f - 2.0f * resonance;
    float db[FILTER_LOOK];
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    analyzer_lines(gfx,0,0,gfx_w,gfx_h);
    analyzer_shape(gfx,&s.past,sr,-84.0f,6.0f,1,0,0,gfx_w,gfx_h);
    gfx_theme(gfx_dim,0.35f);
    gfx_fill();
    gfx_width(1.2f);
    for (int which=0; which<2; which++) {
      for (int i=0; i<FILTER_LOOK; i++) db[i] = which ? filter_look_two(filter_look_freq(i),cutoff,k,1,-k,-1,sr) : filter_look_two(filter_look_freq(i),cutoff,k,0,1,0,sr);
      filter_look_curve(gfx,db,0,0,gfx_w,gfx_h);
      gfx_theme(gfx_dim,0.6f);
      gfx_stroke();
    }
    if (filter_look_moves(s.now,cutoff)) {                    // where mod has moved it
      for (int i=0; i<FILTER_LOOK; i++) db[i] = filter_look_two(filter_look_freq(i),s.now,k,0,0,1,sr);
      filter_look_curve(gfx,db,0,0,gfx_w,gfx_h);
      gfx_theme(gfx_second,0.8f);
      gfx_stroke();
    }
    for (int i=0; i<FILTER_LOOK; i++) db[i] = filter_look_two(filter_look_freq(i),cutoff,k,0,0,1,sr);
    filter_look_main(gfx,db,0,0,gfx_w,gfx_h);
    filter_look_dot(gfx,cutoff,resonance,0,0,gfx_w,gfx_h);
mouse:
    filter_look_mouse(mouse,&cutoff,&resonance,1000.0f,0.3f,0,0,gfx_w,gfx_h);
