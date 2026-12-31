# one filter that can be seven kinds: choose it from the list. it glides from one kind to another, so changing it doesn't click.
# drag the dot in the picture: sideways is the cutoff, and up is the resonance

module multi_filter
group filters
uses filter_look
main kind cutoff resonance
in signal left
in signal right = left
in param kind = 0 min 0 max 6 show low/steep-low/band/high/steep-high/notch/peak   # low lets the low part through. the steep ones take away twice as much
in param cutoff = 1000 min 20 max 18000 unit Hz scale log
in param resonance = 0.3 min 0 max 0.98                               # for band, notch and peak: how narrow it is
in signal mod                                                         # how many octaves to move the cutoff
out signal left_out
out signal right_out
size 240 100 new
include:
    /* for the two filters after each other: how much of what comes in, of the band and of the low part that goes out, and the resonance, the other way around */
    static void multi_filter_make(float kind, float resonance, float to[2][3], float* k) {
      const int which = (int)(kind + 0.5f), is_steep = (which == 1) || (which == 4);
      const float open = 1.0f - resonance;
      memset(to,0,6 * sizeof(float));
      k[0] = is_steep ? 1.848f : 1.4142f * open;                      // without resonance they are flat until the cutoff
      k[1] = is_steep ? 0.765f * open : 1.4142f;
      if (which == 2 || which >= 5) k[0] = 0.05f + 1.95f * open;
      to[1][0] = 1.0f;                                                // the second one does nothing
      for (int i=0; i<=is_steep; i++) {
        to[i][0] = (which >= 3) ? 1.0f : 0.0f;
        if (which <= 1) to[i][2] = 1.0f;
        if (which == 2) to[i][1] = k[i];
        if ((which == 3) || (which == 4)) { to[i][1] = -k[i]; to[i][2] = -1.0f; }
        if (which == 5) to[i][1] = -k[i];
        if (which == 6) to[i][1] = 3.0f * k[i];                       // 12 dB louder
      }
    }
    static void multi_filter_db(float* db, float kind, float cutoff, float resonance, float sr) {
      float to[2][3], k[2];
      multi_filter_make(kind,resonance,to,k);
      for (int i=0; i<FILTER_LOOK; i++) {
        const float hz = filter_look_freq(i);
        db[i] = filter_look_two(hz,cutoff,k[0],to[0][0],to[0][1],to[0][2],sr) + filter_look_two(hz,cutoff,k[1],to[1][0],to[1][1],to[1][2],sr);
      }
    }
state:
    float memory[2][2][2];     // side, filter, and the two parts of it
    float mix[2][3];           // for each filter: how much of what comes in, of the band and of the low part that goes out
    float want[2][3];
    float k[2];                // the resonance, the other way around
    float want_k[2];
    float freq;
    float speed;
    int started;
    float now;                 // the cutoff with mod, for the picture
    analyzer_past past;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    multi_filter_make(kind,resonance,s.want,s.want_k);
    if (!s.started) {
      memcpy(s.mix,s.want,sizeof(s.mix));
      memcpy(s.k,s.want_k,sizeof(s.k));
      s.freq = cutoff;
      s.started = 1;
    }
sample:
    float sound[2] = { left, right };
    s.freq += s.speed * (cutoff - s.freq);
    const float hz = fminf(fmaxf((mod != 0.0f) ? s.freq * exp2f(mod) : s.freq,10.0f),0.45f * sr);
    const float g = tanf(3.14159265f * hz / sr);
    for (int i=0; i<2; i++) {
      s.k[i] += s.speed * (s.want_k[i] - s.k[i]);
      for (int j=0; j<3; j++) s.mix[i][j] += s.speed * (s.want[i][j] - s.mix[i][j]);
      const float a = 1.0f / (1.0f + g * (g + s.k[i]));
      for (int side=0; side<2; side++) {
        float* z = s.memory[side][i];
        const float over = sound[side] - z[1];
        const float band = a * (z[0] + g * over);
        const float bottom = z[1] + g * band;
        z[0] = 2.0f * band - z[0];
        z[1] = 2.0f * bottom - z[1];
        sound[side] = s.mix[i][0] * sound[side] + s.mix[i][1] * band + s.mix[i][2] * bottom;
      }
    }
    left_out = sound[0];
    right_out = sound[1];
    s.now = hz;
    analyzer_add(&s.past,0.5f * (sound[0] + sound[1]));
gfx:
    float db[FILTER_LOOK];
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    analyzer_lines(gfx,0,0,gfx_w,gfx_h);
    analyzer_shape(gfx,&s.past,sr,-84.0f,6.0f,1,0,0,gfx_w,gfx_h);
    gfx_theme(gfx_dim,0.35f);
    gfx_fill();
    if (filter_look_moves(s.now,cutoff)) {                            // where mod has moved it
      multi_filter_db(db,kind,s.now,resonance,sr);
      filter_look_curve(gfx,db,0,0,gfx_w,gfx_h);
      gfx_theme(gfx_second,0.8f);
      gfx_width(1.2f);
      gfx_stroke();
    }
    multi_filter_db(db,kind,cutoff,resonance,sr);
    filter_look_main(gfx,db,0,0,gfx_w,gfx_h);
    filter_look_dot(gfx,cutoff,resonance,0,0,gfx_w,gfx_h);
mouse:
    filter_look_mouse(mouse,&cutoff,&resonance,1000.0f,0.3f,0,0,gfx_w,gfx_h);
