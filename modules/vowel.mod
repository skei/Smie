# makes any sound say something: 0 a, 1 e, 2 i, 3 o, 4 u, and what is between them. best with a saw or a pulse coming in

module vowel
group filters
in signal in
in param vowel = 0 min 0 max 4 smooth 0.02
in signal mod                                               # added to the vowel
in param size = 1 min 0.5 max 2                             # less is a larger head
in param mix = 1 smooth 0.01
out signal out
include:
static const float vowel_freq[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 280, 2100, 3000 }, { 450, 800, 2830 }, { 325, 700, 2700 } };
static const float vowel_loud[5][3] = { { 1.0f, 0.5f, 0.1f }, { 1.0f, 0.25f, 0.18f }, { 1.0f, 0.2f, 0.2f }, { 1.0f, 0.3f, 0.08f }, { 1.0f, 0.25f, 0.04f } };
state:
    float ic1[3], ic2[3];
sample:
      float v = fminf(fmaxf(vowel + mod,0.0f),3.9999f);
      int one = (int)v;
      float part = v - (float)one;
      float sum = 0.0f;
      int i;
      for (i=0; i<3; i++) {                                 // three filters that let a small part through
        float f = (vowel_freq[one][i] + part * (vowel_freq[one+1][i] - vowel_freq[one][i])) * size;
        float loud = vowel_loud[one][i] + part * (vowel_loud[one+1][i] - vowel_loud[one][i]);
        float g = tanf(3.14159265f * fminf(f,0.45f * sr) / sr);
        float k = 0.1f + 20.0f / f;
        float a1 = 1.0f / (1.0f + g * (g + k));
        float v1 = a1 * (s.ic1[i] + g * (in - s.ic2[i]));
        float v2 = s.ic2[i] + g * v1;
        s.ic1[i] = 2.0f * v1 - s.ic1[i];
        s.ic2[i] = 2.0f * v2 - s.ic2[i];
        sum += k * v1 * loud;
      }
      out = in + mix * (4.0f * sum - in);
