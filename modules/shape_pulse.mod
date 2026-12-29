# 1 in the first part of the wave, and -1 in the rest. it goes up at 0 and down at width, so it needs two polyblep

module shape_pulse
group phase
in signal phase
in param width = 0.5 min 0.01 max 0.99
in signal pwm             # added to the width
out signal out
sample:
      out = (phase < width + pwm) ? 1.0f : -1.0f;
