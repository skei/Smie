# a line from -1 to 1. it jumps at 0, so put polyblep after it

module shape_saw
group phase
in signal phase
out signal out
sample:
      out = 2.0f * phase - 1.0f;
