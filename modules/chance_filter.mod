# now and then a filter, and another one each time: it takes away the high or the low, keeps a narrow band, or folds the sound
# until it is rough. it moves up or down until the step is over. the picture shows what comes: another pattern gives other
# steps. wire cut from a stutter to on, and it is only heard in the steps that are cut up. made after sa_botage in SA_Toolkit2

module chance_filter
group tempo
main chance cutoff move
in signal left
in signal right = left
in signal on = 1                                               # only while this is above 0. it begins again when it goes up
in param chance = 0.5                                          # how often a step gets one. 1 is all of them
in param step = 1 min 0.25 max 4 face number                   # how long they are. 1 is a quarter note
in param cutoff = 900 min 60 max 8000 unit Hz scale log        # where the filters are in the middle of the step
in param move = 4 min 0 max 8                                  # how far they go, in octaves. the drive gets that much louder
in param resonance = 0.6 min 0 max 0.95
in param low = 1                                               # how often each kind is chosen. 0 is never. low keeps the low
in param high = 1
in param band = 1
in param fold = 0.5
in param pattern = 1 min 1 max 100 face number show whole      # the same number gives the same pattern, every time the song plays
out signal left_out
out signal right_out
meter active
size 240 80
include:
    enum { chance_filter_none, chance_filter_low, chance_filter_high, chance_filter_band, chance_filter_fold };
    /* 0 to 1, always the same for the same place in the song */
    static float chance_filter_random(uint32_t pattern, uint32_t step, uint32_t which) {
      uint32_t x = pattern * 2654435761u ^ (step * 2246822519u + which * 3266489917u);
      x ^= x >> 15; x *= 2246822519u;
      x ^= x >> 13; x *= 3266489917u;
      x ^= x >> 16;
      return (float)(x >> 8) / 16777216.0f;
    }
    /* what a step gets, and which way it goes: from -1 (all the way down) to 1 (all the way up). the sound and the picture both ask here */
    static int chance_filter_choose(uint32_t pattern, uint32_t step, float chance, const float* often, float* way) {
      float all = 0.0f, at;
      const float far = 0.5f + 0.5f * chance_filter_random(pattern,step,12u);
      *way = (chance_filter_random(pattern,step,11u) < 0.5f) ? -far : far;
      for (int i=0; i<4; i++) all += often[i];
      if ((all <= 0.0f) || (chance_filter_random(pattern,step,10u) >= chance)) return chance_filter_none;
      at = chance_filter_random(pattern,step,13u) * all;
      for (int i=0; i<4; i++) {
        if ((often[i] > 0.0f) && (at < often[i])) return i + 1;
        at -= often[i];
      }
      for (int i=3; i>0; i--) if (often[i] > 0.0f) return i + 1;
      return chance_filter_low;
    }
state:
    float z[2][2];
    double step;            // which one we are in
    double count;           // samples since it began
    double length;
    int started;
    int was_on;
    int kind;
    float way;
    float g;
    float loud;
    uint32_t wait;
    float last[2];          // what came out, to go softly from one to the next
    float jump[2];
    float fall;
    float active;
init:
    s.fall = expf(-1.0f / (0.0015f * sr));
sample:
      const double place = floor(song_beat / step);
      const int is_on = (on > 0.0f);
      const float in[2] = { left, right };
      const float k = 2.0f - 2.0f * resonance;
      int is_edge = 0;
      if (!s.started || (place != s.step) || (is_on != s.was_on)) {
        const float often[4] = { low, high, band, fold };
        const int before = s.kind;
        const double part = song_beat / step - place;
        s.kind = is_on ? chance_filter_choose((uint32_t)(pattern + 0.5f),(uint32_t)(int64_t)place,chance,often,&s.way) : chance_filter_none;
        s.length = fmax((1.0 - part) * step * 60.0 / fmaxf(song_tempo,10.0f) * sr,1.0);      // what is left of the step
        s.count = 0.0;
        s.wait = 0u;
        for (int i=0; i<2; i++) s.z[i][0] = s.z[i][1] = 0.0f;
        is_edge = s.started && (before || s.kind);
        s.step = place;
        s.was_on = is_on;
        s.started = 1;
      }
      if (s.kind && (s.wait == 0u)) {                          // it moves in small steps, 16 samples each
        const float t = (float)fmin(s.count / s.length,1.0);
        const float octaves = s.way * move * (t - 0.5f);
        const float hz = fminf(fmaxf(cutoff * powf(2.0f,octaves),20.0f),0.45f * sr);
        s.g = tanf(3.14159265f * hz / sr);
        s.loud = powf(2.0f,0.5f * fabsf(s.way) * move * ((s.way > 0.0f) ? t : 1.0f - t));
        s.wait = 16u;
      }
      s.wait--;
      s.count += 1.0;
      for (int i=0; i<2; i++) {
        float x = in[i];
        if (s.kind == chance_filter_fold) {                    // what goes above 1 comes down again on the other side
          x = 0.25f * (x * s.loud * 2.0f + 1.0f);
          x = (4.0f * fabsf(x - floorf(x) - 0.5f) - 1.0f) / sqrtf(s.loud * 2.0f);
          x = -x;
        }
        else if (s.kind) {
          float* z = s.z[i];
          const float a = 1.0f / (1.0f + s.g * (s.g + k));
          const float v1 = a * (z[0] + s.g * (x - z[1])), v2 = z[1] + s.g * v1;
          z[0] = 2.0f * v1 - z[0];
          z[1] = 2.0f * v2 - z[1];
          x = (s.kind == chance_filter_low) ? v2 : (s.kind == chance_filter_high) ? x - k * v1 - v2 : v1 * sqrtf(k) * 1.4f;
        }
        s.jump[i] = is_edge ? s.last[i] - x : s.jump[i] * s.fall;
        s.last[i] = x + s.jump[i];
      }
      left_out = s.last[0];
      right_out = s.last[1];
      s.active = s.kind ? 1.0f : 0.0f;
gfx:
    /* eight steps at a time. the line is where the filter is, with what it keeps filled in */
    const char* const names[5] = { "", "low", "high", "band", "fold" };
    const float often[4] = { low, high, band, fold };
    const double first = floor(s.step / 8.0) * 8.0;
    const float w = gfx_w / 8.0f, h = gfx_h;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,h);
    for (int i=0; i<8; i++) {
      const float x = w * (float)i;
      const int is_now = ((double)i == s.step - first);
      float way, y1, y2;
      const int kind = chance_filter_choose((uint32_t)(pattern + 0.5f),(uint32_t)(int64_t)(first + (double)i),chance,often,&way);
      if (is_now) { gfx_theme(gfx_dim,0.25f); gfx_rect(x,0,w,h); }
      if (i > 0) { gfx_theme(gfx_dim,0.3f); gfx_width(1); gfx_line(x,0,x,h); }
      if (!kind) continue;
      y1 = h * (0.5f + 0.055f * way * move);                   // 9 octaves from the bottom to the top
      y2 = h * (0.5f - 0.055f * way * move);
      const int which = (kind == chance_filter_fold) ? gfx_second : gfx_accent;
      const float bright = (is_now && s.kind) ? 1.0f : 0.55f;
      gfx_theme(which,0.3f * bright);
      gfx_begin();
      if (kind == chance_filter_band) { gfx_move(x + 1.0f,y1 - h * 0.1f); gfx_to(x + w - 1.0f,y2 - h * 0.1f); gfx_to(x + w - 1.0f,y2 + h * 0.1f); gfx_to(x + 1.0f,y1 + h * 0.1f); }
      else {
        const float edge = (kind == chance_filter_high) ? 0.0f : h;
        gfx_move(x + 1.0f,y1); gfx_to(x + w - 1.0f,y2); gfx_to(x + w - 1.0f,edge); gfx_to(x + 1.0f,edge);
      }
      gfx_fill();
      gfx_theme(which,bright);
      gfx_width(2);
      gfx_line(x + 1.0f,y1,x + w - 1.0f,y2);
      if (w > 24.0f) { gfx_theme(gfx_bright,bright); gfx_text(x + w * 0.5f,h - 5.0f,10,0,names[kind]); }
    }
    if (s.length > 1.0) {                                      // where we are
      const float x = w * (float)(s.step - first + fmin(s.count / s.length,1.0));
      gfx_theme(gfx_bright,0.7f);
      gfx_width(1);
      gfx_line(x,0,x,h);
    }
