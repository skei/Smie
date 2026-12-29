// for waves that jump. the sample before the jump and the one after it are moved a little, so there is less aliasing.
// t is the phase, from 0 to 1, and the jump is where it starts over. dt is how much the phase moves in one sample.
// what comes out is made for a jump of 2 down, as in a saw from -1 to 1: subtract it. for a jump of 2 up, add it

static inline float polyblep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}

// the same for a wave with a corner, like a triangle: the line changes direction where t starts over. multiply what comes out with
// how much steeper the line gets, for each sample, and add it. a triangle goes from up 4 to down 4 in a wave, and there it is -8 * dt

static inline float polyblamp(float t, float dt) {
  if (t < dt) { t = 1.0f - t / dt; return t * t * t / 6.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 6.0f; }
  return 0.0f;
}
