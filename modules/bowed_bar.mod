# a bar, a wine glass or a singing bowl, with a bow or a wet finger. speed is from an envelope, 0 to 1. it needs a little time to begin.
# without a bow it can be hit with the gate. kind: 0 a bar of metal, 1 the bar of a marimba, 2 a glass, 3 a bowl. after the Synthesis ToolKit

module bowed_bar
group physical
main kind pressure ring bright
tail ring
in signal speed                                             # of the bow
in signal gate                                              # hits it
in signal in                                                # moves it too, with any sound
in param freq = 440 min 20 max 5000 unit Hz scale log
in param kind = 2 min 0 max 3                               # also between them
in param pressure = 0.5                                     # of the bow. much: the high tones begin too
in param ring = 4 min 0.05 max 40 unit s scale log          # until the lowest tone is 60 dB softer
in param bright = 0.4
in param hit = 0.7
out signal out
include:
enum { bowed_bar_tones = 10 };
static const float bowed_bar_kinds[4][bowed_bar_tones] = {
  { 1.0f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 24.82f, 31.87f, 39.81f, 48.63f },
  { 1.0f, 4.02f, 10.72f, 18.07f, 27.3f, 38.3f, 51.1f, 65.7f, 82.1f, 100.3f },
  { 1.0f, 2.32f, 4.25f, 6.63f, 9.38f, 12.22f, 15.4f, 18.9f, 22.7f, 26.8f },
  { 0.998f, 1.002f, 2.979f, 2.993f, 5.698f, 5.71f, 8.998f, 9.015f, 12.807f, 12.833f }        /* two and two, that go in and out of each other */
};
state:
    float x[bowed_bar_tones], y[bowed_bar_tones];           // each tone goes around in a circle
    float c[bowed_bar_tones], n[bowed_bar_tones], level[bowed_bar_tones];
    float touch;                                            // of the sound that comes in
    float grip;                                             // of the bow, as much in each turn for all tones
    int was_open;
block:
    int one = (int)fminf(fmaxf(kind,0.0f),2.0f);
    float part = fminf(fmaxf(kind - (float)one,0.0f),1.0f);
    float total = 0.0f;
    for (int i=0; i<bowed_bar_tones; i++) {
      float tone = bowed_bar_kinds[one][i] + part * (bowed_bar_kinds[one + 1][i] - bowed_bar_kinds[one][i]);
      float f = freq * tone;
      float keep = powf(0.001f,powf(fmaxf(tone,1.0f),1.5f - 1.2f * bright) / (ring * sr));
      s.level[i] = powf(tone,1.4f * bright - 1.4f);
      if (f > 0.45f * sr) { f = 0.0f; keep = 0.0f; s.level[i] = 0.0f; }
      total += s.level[i];
      s.c[i] = keep * cosf(6.2831853f * f / sr);
      s.n[i] = keep * sinf(6.2831853f * f / sr);
    }
    if (total > 0.0f) for (int i=0; i<bowed_bar_tones; i++) s.level[i] /= total;
    s.touch = fminf(20.0f * freq / sr,0.4f);
    s.grip = fminf((0.02f + 0.12f * pressure * pressure) * freq * 100.0f / sr,0.5f);
sample:
    float moves = 0.0f;
    for (int i=0; i<bowed_bar_tones; i++) {
      float x = s.x[i] * s.c[i] - s.y[i] * s.n[i];
      s.y[i] = s.x[i] * s.n[i] + s.y[i] * s.c[i];
      s.x[i] = x;
      moves += x;
    }
    float push = fminf(fmaxf(in,-4.0f),4.0f) * s.touch;
    if ((gate > 0.5f) && !s.was_open) push += hit;
    s.was_open = (gate > 0.5f);
    float bow = fminf(fmaxf(speed,0.0f),2.0f);
    if (bow > 0.0f) {                                       // it holds what it touches, until that slips
      float slip = 0.3f * bow - moves;
      float hold = powf(fabsf(slip) * (6.0f - 3.0f * pressure) + 0.75f,-4.0f);
      push += slip * fminf(hold,1.0f) * s.grip * fminf(bow * 20.0f,1.0f);
    }
    for (int i=0; i<bowed_bar_tones; i++) s.x[i] += push * s.level[i];
    out = moves;
