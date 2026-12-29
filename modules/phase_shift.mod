# moves the phase, and keeps it from 0 to 1. sound into mod is phase modulation, as in most fm synths

module phase_shift
group phase
in signal phase
in param shift = 0 min -1 max 1 smooth 0.01     # 0.5 is half a wave
in signal mod             # added to shift
out signal out
sample:
      out = phase + shift + mod;
      out -= floorf(out);
      if (out >= 1.0f) out = 0.0f;
