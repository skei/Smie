# up to 1, down to -1, and back to 0. it never jumps, so it needs no polyblep

module shape_triangle
group phase
in signal phase
out signal out
sample:
      float t = phase + 0.25f;
      t -= floorf(t);
      out = 1.0f - 4.0f * fabsf(t - 0.5f);
