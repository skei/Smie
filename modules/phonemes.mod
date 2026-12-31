# a small speech synth: two filters that slide from one sound of the voice to the next, with a buzz or a hiss coming in. choose the sound with
# the knob, by clicking in the picture, or with keys from notes and the module subtract: 0 is silence, 1 to 18 are vowels, then l, r, j and w, then
# p, t, k and the hissing ones, and 49 to 52 are m, n and ng. from Tor-Helge Skei's jesusonic script syn_phoneme2 (2009)

module phonemes
group sources
main phoneme freq speed breath
in param freq = 110 min 20 max 2000 unit Hz scale log
in param phoneme = 4 min 0 max 52 face number show whole    # which sound. see the picture
in signal pick                                              # added to phoneme, for a sequencer or a random module
in param speed = 40 min 1 max 1000 unit ms scale log        # how long it takes to slide to the next one
in param size = 1 min 0.5 max 2                             # less is a larger head
in param breath = 0 min 0 max 1 smooth 0.02                 # more hiss in all of them. 1 is a whisper
in param sharp = 1 min 0.3 max 3                            # how narrow the filters are
out signal out
size 230 150
icon b 3 9 8 3 16 3 21 9 m 21 9 3 9 b 3 9 6 19 18 19 21 9
include:
    enum { phonemes_count = 53 };
    typedef struct { const char* name; float low, high, hiss; } phonemes_sound;    /* the two frequencies, and how much of it is noise */
    static const phonemes_sound phonemes_table[phonemes_count] = {
      { "", 100, 1000, 0 }, { "i", 300, 2250, 0 }, { "e", 400, 2000, 0 }, { "E", 550, 1700, 0 }, { "a", 850, 1500, 0 }, { "Q", 620, 950, 0 },
      { "A", 550, 1150, 0 }, { "V", 400, 1100, 0 }, { "W", 300, 1100, 0 }, { "+", 300, 1700, 0 }, { "y", 300, 2050, 0 }, { "0", 400, 1750, 0 },
      { "6", 550, 1400, 0 }, { "G", 650, 1200, 0 }, { "D", 620, 900, 0 }, { "O", 550, 900, 0 }, { "o", 400, 700, 0 }, { "u", 300, 550, 0 },
      { "H", 300, 1300, 0 }, { "w", 350, 650, 0 }, { "j", 250, 2000, 0 }, { "l", 400, 1180, 0 }, { "L", 380, 920, 0 }, { "1", 400, 800, 0 },
      { "J", 350, 1240, 0 }, { "J2", 350, 1100, 0 }, { "r", 420, 1220, 0 }, { "p", 250, 900, 1 }, { "b", 250, 900, 0.8f }, { "T", 200, 1600, 1 },
      { "D", 200, 1600, 0.8f }, { "t", 200, 1900, 1 }, { "d", 200, 1900, 0.8f }, { "k", 200, 2300, 1 }, { "g", 200, 2300, 0.8f }, { "f", 300, 1150, 1 },
      { "v", 300, 1150, 0.8f }, { "8", 450, 1300, 1 }, { "5", 450, 1300, 0.8f }, { "s", 350, 1400, 1 }, { "z", 350, 1400, 0.8f }, { "S", 220, 1800, 1 },
      { "3", 220, 1800, 0.8f }, { "c", 350, 1650, 1 }, { "c2", 350, 1650, 0.8f }, { "x", 400, 1200, 1 }, { "Y", 400, 1200, 0.8f }, { "k2", 420, 1220, 1 },
      { "K", 420, 1220, 0.8f }, { "m", 200, 1200, 0 }, { "N", 200, 1350, 0 }, { "n", 200, 1500, 0 }, { "9", 200, 2200, 0 },
    };
    /* the places in the picture. low and high notes are as far from each other as we hear them */
    static inline float phonemes_x(float high) { return 0.95f - 0.9f * log2f(fmaxf(high,1.0f) / 500.0f) / log2f(5.2f); }
    static inline float phonemes_y(float low) { return 0.1f + 0.8f * log2f(fmaxf(low,1.0f) / 180.0f) / log2f(5.2f); }
    static inline int phonemes_find(float x, float y) {
      int which = 1;
      float nearest = 1e9f;
      for (int i=1; i<phonemes_count; i++) {
        const float a = phonemes_x(phonemes_table[i].high) - x, b = phonemes_y(phonemes_table[i].low) - y, far = a * a * 2.0f + b * b;
        if (far < nearest) { nearest = far; which = i; }
      }
      return which;
    }
state:
    float phase, low, high, hiss, loud;                     // these glide
    double z[2][2];
    uint32_t noise;
    int now, started;
init:
    s.noise = 22222;
sample:
    const float asked = phoneme + pick;
    s.now = (asked > 0.0f) ? (asked < (float)(phonemes_count - 1)) ? (int)(asked + 0.5f) : phonemes_count - 1 : 0;
    const phonemes_sound* p = &phonemes_table[s.now];
    const float is_loud = (s.now > 0) ? 1.0f : 0.0f;
    if (!s.started) { s.low = p->low; s.high = p->high; s.hiss = p->hiss; s.started = 1; }
    const float slide = fminf(1.0f,1000.0f / (speed * sr));
    if (s.now > 0) {                                        // silence doesn't move the mouth
      const int is_stop = (s.now >= 27) && (s.now <= 34);   // p, t, k and so on come at once
      const float much = is_stop ? 1.0f : slide;
      s.low += (p->low - s.low) * slide;
      s.high += (p->high - s.high) * slide;
      s.hiss += (p->hiss - s.hiss) * much;
    }
    s.loud += (is_loud - s.loud) * fmaxf(slide,0.001f);
    s.phase += fminf(freq / sr,0.5f);
    if (s.phase >= 1.0f) s.phase -= 1.0f;
    s.noise = s.noise * 1664525u + 1013904223u;
    const float white = (float)(s.noise >> 8) / 16777216.0f - 0.5f, hissing = s.hiss + (1.0f - s.hiss) * breath;
    const double in = (double)((1.0f - hissing) * (s.phase - 0.5f) + hissing * white);
    double sum = 0.0;
    for (int i=0; i<2; i++) {
      const double wide = (i ? 90.0 : 60.0) / (double)sharp, hz = fmin((double)((i ? s.high : s.low) * size),0.45 * (double)sr);
      const double r = exp(-3.14159265358979 * wide / (double)sr), c = -r * r, b = 2.0 * r * cos(6.28318530717959 * hz / (double)sr);
      const double y = (1.0 - b - c) * in + b * s.z[i][0] + c * s.z[i][1];
      s.z[i][1] = s.z[i][0];
      s.z[i][0] = y;
      sum += y;
    }
    out = 0.4f * (float)sum * s.loud;
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    const float text = fminf(gfx_w / 21.0f,gfx_h / 13.0f);
    for (int i=1; i<phonemes_count; i++) {
      const phonemes_sound* p = &phonemes_table[i];
      const float x = phonemes_x(p->high) * gfx_w, y = phonemes_y(p->low) * gfx_h;
      if ((i > 1) && (p->high == p[-1].high) && (p->low == p[-1].low)) continue;      // b is at the same place as p. the first one is shown
      gfx_theme((i == s.now) ? gfx_accent : (p->hiss > 0.0f) ? gfx_second : gfx_dim,(i == s.now) ? 1.0f : 0.8f);
      gfx_text(x,y + text * 0.35f,text,0,p->name);
    }
    const float x = phonemes_x(s.high) * gfx_w, y = phonemes_y(s.low) * gfx_h;
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    if (s.now > 0) gfx_circle(x,y,text * 0.8f);
    gfx_text(4.0f,gfx_h - 4.0f,text * 1.5f,-1,phonemes_table[s.now].name);
mouse:
    if (mouse_down) phoneme = (float)phonemes_find(mouse_x / gfx_w,mouse_y / gfx_h);
    if (mouse_wheel != 0.0f) phoneme = phoneme + mouse_wheel;
