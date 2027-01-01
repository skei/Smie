# seven saws, a little out of tune with each other. big and wide, for pads and leads

module saws
group sources
in param freq = 110 min 20 max 10000 unit Hz scale log
in param detune = 0.25 min 0 max 1         # 1 = the outer ones are a semitone away
in param width = 0.8                       # 0 = mono
in signal fm                               # added to the frequency, in Hz
out signal left
out signal right
include:
static float saws_blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}
static const float saws_place[7] = { 0.0f, -0.19f, 0.21f, -0.57f, 0.61f, -1.0f, 0.97f };     /* how much out of tune, and to which side */
static const float saws_start[7] = { 0.0f, 0.37f, 0.71f, 0.13f, 0.83f, 0.55f, 0.29f };
state:
    float phase[7];
    float ratio[7];
    float to_left[7];
    float to_right[7];
init:
    for (int i=0; i<7; i++) s.phase[i] = (saws_start[i] + copy_start < 1.0f) ? saws_start[i] + copy_start : saws_start[i] + copy_start - 1.0f;
block:
    for (int i=0; i<7; i++) {
      float side = saws_place[(i == 0) ? 0 : 7 - i] * width;      // so the highest isn't always to the right
      s.ratio[i] = powf(2.0f,saws_place[i] * detune / 12.0f);
      s.to_left[i] = 0.5f * sqrtf(0.5f - 0.5f * side);           // seven at once are about as loud as one
      s.to_right[i] = 0.5f * sqrtf(0.5f + 0.5f * side);
    }
sample:
      float base = fabsf(freq + fm) / sr;
      left = 0.0f;
      right = 0.0f;
      for (int i=0; i<7; i++) {
        float dt = base * s.ratio[i];
        float x;
        if (dt > 0.5f) dt = 0.5f;
        x = 2.0f * s.phase[i] - 1.0f;
        if (dt > 0.0f) x -= saws_blep(s.phase[i],dt);
        left += x * s.to_left[i];
        right += x * s.to_right[i];
        s.phase[i] += dt;
        if (s.phase[i] >= 1.0f) s.phase[i] -= 1.0f;
      }
