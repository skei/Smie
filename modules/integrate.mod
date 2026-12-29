# adds all the samples together, the opposite of slope. keep is how much is left in the next sample: with a little less than 1, it always
# finds its way back to 0

module integrate
group building blocks
in signal in
in param keep = 0.999 min 0 max 1 face number
out signal out
state:
    float sum;
sample:
      s.sum = s.sum * keep + in;
      if (fabsf(s.sum) > 1e6f) s.sum = 0.0f;                  // with keep at 1 it could grow for ever
      out = s.sum;
