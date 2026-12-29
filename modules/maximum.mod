# the highest of the two

module maximum
group math
in signal a
in signal b
out signal out
sample:
      out = (a > b) ? a : b;
