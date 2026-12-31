# makes partials: a tone and its overtones, as a list of sines, for the other modules called partials_ and something. partials_sound plays them.
# spacing says where the overtones are, from an ordinary tone (0) to a bell, a bar, a drum or something that doesn't exist (1)

module partials
group partials
icon m 4 20 4 3 m 8 20 8 8 m 12 20 12 11 m 16 20 16 14 m 20 20 20 16
uses gfx
main freq kind spacing tilt
in param freq = 110 min 20 max 10000 unit Hz scale log
in param count = 64 min 1 max 512 face number show whole       # how many sines. more is brighter, and costs more
in param kind = 5 min 0 max 14 show string/wide/narrow/bar/skin/bell/primes/golden/fifths/octaves/moved/folded/pairs/random/crowded
in param spacing = 0 min 0 max 1                               # how much of it. 0 is an ordinary tone, whatever kind is
in param tilt = 6 min 0 max 24 unit dB                         # how much softer each octave is. 0 is a sharp buzz, 6 is like a saw, 12 and more is soft
in param even = 1 min 0 max 1                                  # how loud the 2nd, 4th, 6th and so on are. 0 is hollow
in param drift = 0 min 0 max 100 unit ct                       # each of them wanders up and down by itself, so far
in param speed = 0.5 min 0.02 max 20 unit Hz scale log         # and about so fast
in values loud like bars                                       # how loud each of them is, with the first one first. then only as many as there are bars are heard
out partials out
size 260 100
tables:
    float up[partials_most];                                   // octaves above the first
    float place[15][partials_most];                            // the same for each kind of spacing
prepare:
    for (int i=0, prime=2; i<partials_most; i++, prime++) {
      for (int j=2; j*j<=prime; j++) if (prime % j == 0) { prime++; j = 1; }                 // the next one that can't be divided
      tables.up[i] = log2f((float)(i + 1));
      for (int kind=0; kind<15; kind++) tables.place[kind][i] = log2f(partials_ratio(kind,i,(float)prime));
    }
state:
    partials_own made;
    partials_look look;
    float phase[partials_most], rate[partials_most];           // of the drift
    float bar[partials_most];
    int bars, seen, wait;
include:
    // the frequency of number i, where the first one is number 0, as so many times the tone

    static float partials_ratio(int kind, int i, float prime) {
      static const float skin[12] = { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.6f, 3.652f, 4.06f, 4.154f };
      static const float bell[12] = { 0.5f, 1.0f, 1.2f, 1.5f, 2.0f, 2.51f, 2.66f, 3.01f, 4.1f, 5.4f, 6.8f, 8.2f };
      const float n = (float)(i + 1);
      switch (kind) {
        case 0:  return n * sqrtf(1.0f + 0.0008f * (n * n - 1.0f));             // stiff, as in a piano
        case 1:  return powf(n,1.15f);
        case 2:  return powf(n,0.85f);
        case 3:  return (2.0f * n + 1.0f) * (2.0f * n + 1.0f) / 9.0f;           // a bar that is free at both ends
        case 4:  return (i < 12) ? skin[i] : 1.02f * sqrtf(8.0f * n) / 2.405f;  // a round skin. high up there are more and more of them
        case 5:  return (i < 12) ? bell[i] : 8.2f * powf(n / 12.0f,1.3f);
        case 6:  return prime * 0.5f;
        case 7:  return 1.0f + 0.6180340f * (float)i;
        case 8:  return powf(1.5f,(float)(i % 7)) * exp2f((float)(i / 7));
        case 9:  return exp2f((float)(i % 8) + 0.004f * (float)(i / 8) * ((i & 1) ? 1.0f : -1.0f));
        case 10: return i ? n + 0.3f : 1.0f;
        case 11: { const int j = i % 48; return ((j < 24) ? (float)(j + 1) : 47.5f - (float)j) * (1.0f + 0.003f * (float)(i / 48)); }
        case 12: return i ? n * ((i & 1) ? 1.006f : 0.994f) : 1.0f;
        case 13: return i ? n + 0.8f * (partials_chance((uint32_t)i) - 0.5f) : 1.0f;
        default: return 1.0f + 4.0f * log2f(n);
      }
    }
init:
    uint32_t seed = 77u;
    for (int i=0; i<partials_most; i++) { s.phase[i] = partials_random(&seed); s.rate[i] = 0.5f + partials_random(&seed); }
sample:
    if (values_is_new(loud,&s.seen)) {
      s.bars = loud ? loud->size : 0;
      if (s.bars > partials_most) s.bars = partials_most;
      for (int i=0; i<s.bars; i++) s.bar[i] = loud->now[i];
    }
    if (partials_due(&s.wait,sr)) {
      const int now = (int)(count + 0.5f), frames = partials_frames(sr);
      const float* place = tables.place[(int)(kind + 0.5f)];
      const float softer = -tilt * 0.16609640f, wander = drift / 1200.0f * 0.6931472f, more = speed * (float)frames / sr;
      float sum = 0.0f;
      for (int i=0; i<now; i++) {
        float hz = freq * partials_exp2(tables.up[i] + (place[i] - tables.up[i]) * spacing);
        if (wander > 0.0f) {
          s.phase[i] += s.rate[i] * more;
          s.phase[i] -= floorf(s.phase[i]);
          const float x = 2.0f * s.phase[i] - 1.0f;            // soft, and nearly a sine
          hz *= 1.0f + wander * 4.0f * x * (1.0f - fabsf(x));
        }
        float level = partials_exp2(tables.up[i] * softer) * ((i & 1) ? even : 1.0f);
        if (wired_loud) level = (i < s.bars) ? level * s.bar[i] * fabsf(s.bar[i]) : 0.0f;
        s.made.hz[i] = hz;
        s.made.level[i] = level;
        if (hz < 0.45f * sr) sum += level * level;
      }
      const float same = (sum > 1e-12f) ? 0.5f / (wired_loud ? fmaxf(sqrtf(sum),1.0f) : sqrtf(sum)) : 0.0f;       // as loud with many as with few
      for (int i=0; i<now; i++) s.made.level[i] *= same;
      s.made.list.count = now;
      s.made.list.frames = frames;
      s.made.list.freq = freq;
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
