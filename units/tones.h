// tones: many sines at once, each with its own frequency and loudness, for modules that make sound of something else. write "uses tones" in a module.
//
//   state:    tones_bank bank;
//   block:    tones_begin(&s.bank);                                                   before the block
//             tones_set(&s.bank,which,hz,left,right,sr,frames);                       for each of them, up to 96. it glides there during the block
//   sample:   float l = 0.0f, r = 0.0f;  tones_play(&s.bank,&l,&r);
//
//   tones_pitch(tune,step,count,freq,octaves)    the frequency of a step, where 0 is the lowest. tune: 0 = free, so all of them are spread over
//                                                the octaves, 1 = semitones, 2 = major, 3 = minor, 4 = pentatonic, 5 = whole tones, 6 = overtones of freq
//   tones_steps(tune,octaves)                    how many steps there are in so many octaves, up to 96

enum { tones_most = 96, tones_tunes = 7 };

typedef struct {
  float c[tones_most], d[tones_most];                       // the cosine and sine of where each of them is
  float step_c[tones_most], step_d[tones_most];             // and of one sample
  float hz[tones_most];
  float left[tones_most], right[tones_most];
  float more_left[tones_most], more_right[tones_most];      // for each sample
  int   used[tones_most], count, started;                   // the ones that sound
  uint32_t seed;
} tones_bank;

static inline int tones_steps(int tune, float octaves) {
  static const int many[tones_tunes] = { 0, 12, 7, 7, 5, 6, 0 };
  if (tune <= 0) return tones_most;
  const int count = (tune >= 6) ? (int)(exp2f(octaves) + 0.5f) : (int)((float)many[tune] * octaves + 1.5f);
  return (count < 1) ? 1 : (count > tones_most) ? tones_most : count;
}

static inline float tones_pitch(int tune, int step, int count, float freq, float octaves) {
  static const int scales[tones_tunes][8] = { { 0 }, { 0 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 3, 5, 7, 10 }, { 0, 2, 4, 6, 8, 10 }, { 0 } };
  static const int many[tones_tunes] = { 0, 12, 7, 7, 5, 6, 0 };
  if (tune <= 0) return freq * exp2f(octaves * (float)step / (float)((count > 1) ? count - 1 : 1));
  if (tune >= 6) return freq * (float)(step + 1);
  if (tune == 1) return freq * exp2f((float)step / 12.0f);
  return freq * exp2f((float)(step / many[tune]) + (float)scales[tune][step % many[tune]] / 12.0f);
}

static inline void tones_begin(tones_bank* t) {
  if (!t->started) {                                        // each begins at another place, so they don't all go up at once
    t->started = 1;
    t->seed = 12345u;
    for (int i=0; i<tones_most; i++) {
      t->seed = t->seed * 1664525u + 1013904223u;
      const float a = 6.2831853f * (float)(t->seed >> 8) / 16777216.0f;
      t->c[i] = cosf(a);
      t->d[i] = sinf(a);
      t->step_c[i] = 1.0f;
    }
  }
  t->count = 0;
}

static inline void tones_set(tones_bank* t, int which, float hz, float left, float right, float sr, int frames) {
  if ((which < 0) || (which >= tones_most) || (frames < 1)) return;
  if (!(hz < 0.45f * sr) || !(hz > 0.0f)) left = right = 0.0f;
  if ((left == 0.0f) && (right == 0.0f) && (fabsf(t->left[which]) + fabsf(t->right[which]) < 1e-7f)) { t->left[which] = t->right[which] = 0.0f; return; }
  if ((hz != t->hz[which]) && (hz < 0.45f * sr) && (hz > 0.0f)) {
    t->hz[which] = hz;
    t->step_c[which] = cosf(6.2831853f * hz / sr);
    t->step_d[which] = sinf(6.2831853f * hz / sr);
  }
  const float size = 1.5f - 0.5f * (t->c[which] * t->c[which] + t->d[which] * t->d[which]);        // it stays on the circle
  t->c[which] *= size;
  t->d[which] *= size;
  t->more_left[which] = (left - t->left[which]) / (float)frames;
  t->more_right[which] = (right - t->right[which]) / (float)frames;
  t->used[t->count++] = which;
}

static inline void tones_play(tones_bank* t, float* left, float* right) {
  float l = 0.0f, r = 0.0f;
  for (int j=0; j<t->count; j++) {
    const int i = t->used[j];
    const float c = t->c[i] * t->step_c[i] - t->d[i] * t->step_d[i];
    t->d[i] = t->d[i] * t->step_c[i] + t->c[i] * t->step_d[i];
    t->c[i] = c;
    t->left[i] += t->more_left[i];
    t->right[i] += t->more_right[i];
    l += t->left[i] * t->d[i];
    r += t->right[i] * t->d[i];
  }
  *left += l;
  *right += r;
}
