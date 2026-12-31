# a warm lowpass filter, 24 dB per octave, like in old synths. it whistles by itself when resonance is near 1.
# drag the dot in the picture: sideways is the cutoff, and up is the resonance

module ladder
group filters
uses filter_look
in signal in
in param cutoff = 1000 min 20 max 18000 unit Hz scale log
in param resonance = 0.3
in param drive = 1 min 0.25 max 8 scale log     # how hard it is pushed
in signal mod             # added to the cutoff, in Hz
out signal out
size 240 100 new
state:
    float z[4];
    float cutoff;    // these follow the knobs in about 5 ms, so they don't click
    float feedback;
    float drive;
    float speed;
    int started;
    float now;       // the cutoff with mod, for the picture
    analyzer_past past;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    if (!s.started) { s.cutoff = cutoff; s.feedback = 4.4f * resonance; s.drive = drive; s.started = 1; }
sample:
      float f, g, a, b, x, old;
      s.cutoff += s.speed * (cutoff - s.cutoff);
      s.feedback += s.speed * (4.4f * resonance - s.feedback);
      s.drive += s.speed * (drive - s.drive);
      f = s.cutoff + mod;
      if (f < 10.0f) f = 10.0f;
      if (f > 0.45f * sr) f = 0.45f * sr;
      g = tanf(3.14159265f * f / sr);
      b = 1.0f / (1.0f + g);
      a = g * b;
      old = b * (((s.z[0] * a + s.z[1]) * a + s.z[2]) * a + s.z[3]);                 // what comes back from the end
      x = in * s.drive * (1.0f + 0.5f * s.feedback);                                 // else the bass disappears with resonance
      x = tanhf((x - s.feedback * old) / (1.0f + s.feedback * a * a * a * a));
      for (int i=0; i<4; i++) {
        float v = a * (x - s.z[i]);
        x = v + s.z[i];
        s.z[i] = x + v;
      }
      out = x;
      s.now = f;
      analyzer_add(&s.past,x);
gfx:
    float db[FILTER_LOOK];
    const float feedback = fminf(4.4f * resonance,3.9f), louder = 20.0f * log10f(1.0f + 2.2f * resonance);      // from 3.96 it whistles
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    analyzer_lines(gfx,0,0,gfx_w,gfx_h);
    analyzer_shape(gfx,&s.past,sr,-84.0f,6.0f,1,0,0,gfx_w,gfx_h);
    gfx_theme(gfx_dim,0.35f);
    gfx_fill();
    gfx_width(1.2f);
    if (filter_look_moves(s.now,cutoff)) {                    // where mod has moved it
      for (int i=0; i<FILTER_LOOK; i++) db[i] = louder + filter_look_four(filter_look_freq(i),s.now,feedback,sr);
      filter_look_curve(gfx,db,0,0,gfx_w,gfx_h);
      gfx_theme(gfx_second,0.8f);
      gfx_stroke();
    }
    for (int i=0; i<FILTER_LOOK; i++) db[i] = louder + filter_look_four(filter_look_freq(i),cutoff,feedback,sr);
    filter_look_main(gfx,db,0,0,gfx_w,gfx_h);
    filter_look_dot(gfx,cutoff,resonance,0,0,gfx_w,gfx_h);
mouse:
    filter_look_mouse(mouse,&cutoff,&resonance,1000.0f,0.3f,0,0,gfx_w,gfx_h);
