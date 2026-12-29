# something that is hit, like a bar, a bell or a plate: eight tones that ring. opens with the gate, or put your own sound in.
# shape goes from a string (0) to a bar (1) to a bell (2)

module modal
group sources
main shape ring
tail ring
in signal gate
in signal in                                                # hits it too, with any sound
in param freq = 220 min 20 max 5000 unit Hz scale log
in param shape = 1 min 0 max 2
in param ring = 2 min 0.05 max 30 unit s scale log          # until the lowest tone is 60 dB softer
in param bright = 0.5                                       # how loud and long the high tones are
in param hit = 1
out signal out
include:
static const float modal_tones[3][8] = {
  { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f },
  { 1.0f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 24.82f, 31.87f },
  { 1.0f, 2.0f, 2.4f, 3.0f, 4.0f, 5.33f, 6.65f, 8.1f }
};
state:
    float x[8], y[8];        // each tone goes around in a circle
    float c[8], n[8];        // how far for each sample, and how much smaller
    float level[8];
    int was_open;
block:
    int one = (int)shape;
    int two = (one < 2) ? one + 1 : 2;
    int i;
    for (i=0; i<8; i++) {
      float tone = modal_tones[one][i] + (shape - (float)one) * (modal_tones[two][i] - modal_tones[one][i]);
      float f = freq * tone;
      float loud = powf(0.25f + 0.75f * bright,(float)i);
      float time = ring * powf(tone,2.0f * bright - 2.0f);
      float keep = powf(0.001f,1.0f / (time * sr));
      if (f > 0.45f * sr) { f = 0.0f; loud = 0.0f; keep = 0.0f; }
      s.c[i] = keep * cosf(6.2831853f * f / sr);
      s.n[i] = keep * sinf(6.2831853f * f / sr);
      s.level[i] = loud * 0.4f;
    }
sample:
      float push = in;
      int k;
      if ((gate > 0.5f) && !s.was_open) push += hit;
      s.was_open = (gate > 0.5f);
      for (k=0; k<8; k++) {
        float x = s.x[k] * s.c[k] - s.y[k] * s.n[k];
        s.y[k] = s.x[k] * s.n[k] + s.y[k] * s.c[k];
        s.x[k] = x + push * s.level[k];
        out += s.y[k];
      }
