# one sound, somewhere between left (-1) and right (1)

module pan
group mixing
in signal in
in param place = 0 min -1 max 1 smooth 0.005
in signal mod             # added to the place
out signal left
out signal right
sample:
      float p = place + mod;
      if (p < -1.0f) p = -1.0f;
      if (p > 1.0f) p = 1.0f;
      left = in * sqrtf(1.0f - p);                          // 1 in the middle, and the same loudness everywhere
      right = in * sqrtf(1.0f + p);
