# how loud each octave is, from a row of values: bars that you draw, or what another sound does. the first is the lowest octave. it moves smoothly
# inside each octave, so it is good for rhythms where the high and the low tones come at different times

module wavelets_loud
group spectrum
uses values
main amount
in wavelets in
in values loud like bars                                   # 0 is off, 1 is as it was. nine of them is one for each octave
in param amount = 1 min 0 max 1
out wavelets out
state:
    wavelets_own made;
    float want[wavelets_levels + 1], now[wavelets_levels + 1];
    int started;
sample:
    if (in) {
      wavelets_copy(&s.made,in);
      for (int i=0; i<=in->levels; i++) {
        const float at = ((float)((i < 8) ? i : 8) + 0.5f) / 9.0f, x = loud ? values_limit(values_step(loud,0,at)) : 1.0f;
        s.want[i] = 1.0f + amount * (x * x - 1.0f);
        if (!s.started) s.now[i] = s.want[i];
        const float step = (s.want[i] - s.now[i]) / (float)in->count[i];
        for (int k=0; k<in->count[i]; k++) s.made.list[i][k] *= s.now[i] + step * (float)(k + 1);
        s.now[i] = s.want[i];
      }
      s.started = 1;
      out = &s.made.piece;
    }
