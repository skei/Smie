# never less than low, never more than high

module limit
group math
in signal in
in param low = 0 min -20000 max 20000 face number
in param high = 1 min -20000 max 20000 face number
out signal out
sample:
      out = in;
      if (out > high) out = high;
      if (out < low) out = low;
