# one of four signals, or a mix of two that are beside each other. 1.5 is halfway between a and b... use a slider or steps to choose

module select
group mixing
in signal a
in signal b
in signal c
in signal d
in param which = 1 min 1 max 4 smooth 0.01
out signal out
sample:
      const float all[5] = { a, b, c, d, d };
      int one = (int)(which - 1.0f);
      float part = which - 1.0f - (float)one;
      out = all[one] + part * (all[one + 1] - all[one]);
