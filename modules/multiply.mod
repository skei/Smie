# one signal times another, like a sound and an envelope

module multiply
group math
in signal a
in signal b = 1
out signal out
sample:
      out = a * b;
