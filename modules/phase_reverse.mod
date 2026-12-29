# the wave backwards

module phase_reverse
group phase
in signal phase
out signal out
sample:
      out = 1.0f - phase;
