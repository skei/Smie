# two sounds become one, piece by piece: both are split into small square waves, and for each of them the one that is strongest wins. then only the
# strongest in each octave are kept, and they can all be made equally loud. it is rough and digital, like a file that is far too small. after Tor-Helge
# Skei's fx_haarmorph (2009). alone it works too: then nothing is morphed

module wavelet_morph
group effects
uses wavelets
latency 0.01 or 0.025 0.045 0.09                            # 0.01 is square. a longer one is rounder
tail latency
main morph keep square
in signal a
in signal b
in param morph = 0.5                                        # 0 is a, 1 is b, and in the middle the strongest wins
in param how = 0 min 0 max 1 show strongest/shape           # shape: the loudness of each piece is from one of them, and the direction from the other
in param keep = 0.3 min 0.01 max 1 scale log                # how many of the pieces are left
in param square = 0 min 0 max 1                             # all that are left in an octave become equally loud
in param mix = 1 smooth 0.01
out signal out
icon m 2 16 6 16 6 6 11 6 11 18 15 18 15 9 19 9 19 14 22 14
state:
    wavelets_sound sound[2];
    float before[65536];                                    // a itself, as late as the rest
    uint32_t pos, late;
init:
    wavelets_start(&s.sound[0],latency,sr);
    wavelets_start(&s.sound[1],latency,sr);
    s.late = (uint32_t)(latency * sr);
    if (s.late > 65535u) s.late = 65535u;
sample:
    float wet, unused;
    const int is_new = wavelets_next(&s.sound[0],a,&wet);
    wavelets_next(&s.sound[1],b,&unused);
    if (is_new) {
      const float part = wired_b ? morph : 0.0f;
      for (int i=0; i<=s.sound[0].levels; i++) {
        float* x = s.sound[0].list[i];
        const float* y = s.sound[1].list[i];
        const int count = s.sound[0].count[i];
        float loudest = 0.0f;
        for (int k=0; k<count; k++) {
          if (how > 0.5f) x[k] = copysignf(powf(fabsf(x[k]) + 1e-9f,1.0f - part) * powf(fabsf(y[k]) + 1e-9f,part),(part > 0.5f) ? y[k] : x[k]);
          else if (fabsf(y[k]) * part > fabsf(x[k]) * (1.0f - part)) x[k] = y[k];
          loudest = fmaxf(loudest,fabsf(x[k]));
        }
        float low = 0.0f, high = loudest;                   // how loud a piece must be, so the right number of them is left
        const float want = keep * (float)count;
        if (keep < 0.999f) for (int turn=0; turn<12; turn++) {
          const float middle = 0.5f * (low + high);
          int over = 0;
          for (int k=0; k<count; k++) if (fabsf(x[k]) > middle) over++;
          if ((float)over > want) low = middle; else high = middle;
        }
        float sum = 0.0f;
        int left = 0;
        for (int k=0; k<count; k++) {
          if (fabsf(x[k]) < low) x[k] = 0.0f;
          if (x[k] != 0.0f) { sum += x[k] * x[k]; left++; }
        }
        const float same = left ? sqrtf(sum / (float)left) : 0.0f;
        for (int k=0; k<count; k++) if (x[k] != 0.0f) x[k] += (copysignf(same,x[k]) - x[k]) * square;
      }
      wavelets_finish(&s.sound[0]);
      wavelets_finish(&s.sound[1]);
    }
    s.before[s.pos & 65535u] = a;
    out = s.before[(s.pos - s.late) & 65535u] * (1.0f - mix) + wet * mix;
    s.pos++;
