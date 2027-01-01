# where we are in the wave: goes from 0 to 1, and starts over. connect phase to one of the shapes, and step to polyblep.
# to sync it, connect wrap from another phasor to sync, or a gate

module phasor
group phase
in param freq = 110 min 0.01 max 20000 unit Hz scale log
in signal fm              # added to the frequency, in Hz. it can also go backwards
in signal sync            # starts over when this goes up from 0
out signal phase          # 0 to 1
out signal step           # how much the phase moves in one sample
out signal wrap           # 0, but not when the phase starts over. then it says how much of the sample was left, so sync is exact
state:
    float phase;
    float wrap;
    float last;
init:
    s.phase = copy_start;
sample:
      step = (freq + fm) / sr;
      step = (step < -0.5f) ? -0.5f : (step > 0.5f) ? 0.5f : step;
      wrap = s.wrap;
      if ((sync > 0.0f) && (s.last <= 0.0f)) {
        wrap = (sync < 1.0f) ? sync : 1.0f;
        s.phase = (1.0f - wrap) * step;
        if (s.phase < 0.0f) s.phase += 1.0f;
      }
      s.last = sync;
      phase = s.phase;
      s.phase += step;
      s.wrap = 0.0f;
      if (s.phase >= 1.0f) { s.phase -= 1.0f; s.wrap = 1.0f - s.phase / step; }
      else if (s.phase < 0.0f) { s.wrap = 1.0f - s.phase / step; s.phase += 1.0f; }
