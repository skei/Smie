# the softest wave. fm moves the frequency

module sine
group sources
in param freq = 220 min 20 max 10000 unit Hz scale log
in signal fm              # added to the frequency, in Hz
out signal out
state:
    float phase;
init:
    s.phase = copy_start;
sample:
      out = sinf(6.2831853f * s.phase);
      s.phase += (freq + fm) / sr;
      s.phase -= floorf(s.phase);
