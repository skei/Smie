# from one range to another, like pressure from 0 to 1, to detune from 0.1 to 0.3.
# the range can also be turned around: high can be less than low

module scale
group math
in signal in
in param from_low = 0 min -20000 max 20000 face number
in param from_high = 1 min -20000 max 20000 face number
in param to_low = 0 min -20000 max 20000 face number
in param to_high = 1 min -20000 max 20000 face number
out signal out
sample:
      float range = from_high - from_low;
      out = (range != 0.0f) ? to_low + (in - from_low) * (to_high - to_low) / range : to_low;
