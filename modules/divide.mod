# a divided by b. 0 when b is 0

module divide
group math
in signal a
in signal b = 1
out signal out
sample:
      out = (b != 0.0f) ? a / b : 0.0f;
