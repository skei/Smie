# up from 0 to 1 and down again, as soft as it can be. multiply it with a wave, and nothing is heard where the phase starts over

module shape_window
group phase
in signal phase
out signal out
sample:
      out = 0.5f - 0.5f * cosf(6.2831853f * phase);
