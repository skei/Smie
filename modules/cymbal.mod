# a thin plate of metal with 24 tones that don't fit together. hit it with the gate, or put a sound in. in a loop with bow it screams:
# from here to string in bow, and from bow to in

module cymbal
group physical
main ring bright
tail ring
in signal gate
in signal in
in param freq = 300 min 40 max 3000 unit Hz scale log
in param spread = 0.5                                       # how far it is between the tones
in param ring = 5 min 0.05 max 40 unit s scale log          # until the lowest tone is 60 dB softer
in param bright = 0.6                                       # how loud and long the high tones are
in param hit = 1
out signal out
state:
    float x[24], y[24];                                     // each tone goes around in a circle
    float c[24], n[24], level[24];
    int was_open;
block:
    for (int i=0; i<24; i++) {
      float odd = sinf((float)i * 12.9898f) * 0.12f;        // always the same, but without a system
      float tone = powf(1.0f + (float)i * 0.5f,0.6f + 1.2f * spread) * (1.0f + ((i > 0) ? odd : 0.0f));
      float f = freq * tone;
      float keep = powf(0.001f,powf(tone,1.2f - 1.2f * bright) / (ring * sr));
      s.level[i] = 0.12f * powf(tone,1.5f * bright - 1.5f);
      if (f > 0.45f * sr) { f = 0.0f; keep = 0.0f; s.level[i] = 0.0f; }
      s.c[i] = keep * cosf(6.2831853f * f / sr);
      s.n[i] = keep * sinf(6.2831853f * f / sr);
    }
early:
    for (int i=0; i<24; i++) {
      float x = s.x[i] * s.c[i] - s.y[i] * s.n[i];
      s.y[i] = s.x[i] * s.n[i] + s.y[i] * s.c[i];
      s.x[i] = x;
      out += x;
    }
sample:
    float push = fminf(fmaxf(in,-4.0f),4.0f);
    if ((gate > 0.5f) && !s.was_open) push += hit;
    s.was_open = (gate > 0.5f);
    for (int i=0; i<24; i++) s.x[i] += push * s.level[i];
