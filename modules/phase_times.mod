# several waves for each one that comes in. whole numbers are overtones that never drift. step goes on to polyblep

module phase_times
group phase
in signal phase
in signal step
in param times = 2 min 1 max 32 face number show whole
out signal out
out signal step_out
sample:
      out = phase * times;
      out -= floorf(out);
      step_out = step * times;
