# two sounds become one, small wave by small wave. strongest takes the one that is loudest in each place, so the hits of one and the tones of the other can both
# be heard. shape takes the loudness from both, and the rest from one. both must come from to_wavelets with the same latency

module wavelets_mix
group spectrum
main mix
in wavelets a
in wavelets b
in param mix = 0.5                                         # 0 is a, and 1 is b
in param how = 1 min 0 max 2 show mix/strongest/shape
out wavelets out
state:
    wavelets_own made;
sample:
    if (a || b) {
      wavelets_copy(&s.made,a ? a : b);
      const int kind = (int)(how + 0.5f);
      if (wavelets_same(a,b)) for (int i=0; i<=a->levels; i++) {
        for (int k=0; k<a->count[i]; k++) {
          const float x = a->list[i][k], y = b->list[i][k];
          s.made.list[i][k] = (kind == 0) ? x + mix * (y - x)
            : (kind == 1) ? ((fabsf(y) * mix > fabsf(x) * (1.0f - mix)) ? y : x)
            : copysignf(powf(fabsf(x) + 1e-9f,1.0f - mix) * powf(fabsf(y) + 1e-9f,mix),(mix > 0.5f) ? y : x);
        }
      }
      out = &s.made.piece;
    }
