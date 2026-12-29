# adds up to four signals together

module mix
group mixing
in signal a
in signal b
in signal c
in signal d
out signal out
sample:
      out = a + b + c + d;
