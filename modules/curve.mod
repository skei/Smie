# bends something that goes from 0 to 1. above 1 it begins slowly, below 1 it begins fast

module curve
group math
in signal in
in param curve = 2 min 0.1 max 10 scale log
out signal out
sample:
      out = powf(fabsf(in),curve);
      if (in < 0.0f) out = -out;
