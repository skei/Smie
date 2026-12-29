# the lowest of the two

module minimum
group math
in signal a
in signal b
out signal out
sample:
      out = (a < b) ? a : b;
