# things that rattle: small objects that hit each other by chance, inside something that rings. each time the gate opens it is shaken once,
# and what comes in to move shakes it all the time, like a sound or an lfo. after the Synthesis ToolKit

module shaker
group physical
main kind ring
tail 1
in signal gate
in signal move
in param kind = 0 min 0 max 17 show maraca/cabasa/sekere/tambourine/sleighbells/bamboo/sandpaper/can/sticks/crunch/stones/gravel/mug/coins/guiro/wrench/water/angklung
in param force = 0.7
in param many = 1 min 0.05 max 20 scale log                 # how many objects there are, compared to usual
in param ring = 1 min 0.1 max 50 scale log                  # how long it moves, compared to usual
in param tune = 0 min -36 max 36 unit st
out signal out
include:
typedef struct {
  float objects;
  float decay;       // how much of the movement is left after one sample, at 44100 Hz
  float sound;       // the same for the noise of one hit
  float gain;
  float vary;        // each hit has a little different tone
  int shape;         // what is taken away after the filters: 0 = nothing, 1 = the low part, 2 = the low part and the very high part
  int count;
  float freq[7], radius[7], level[7];
} shaker_kind;
static const shaker_kind shaker_kinds[18] = {
  { 25.0f, 0.999f, 0.95f, 4.0f, 0.0f, 1, 1, {3200.0f}, {0.96f}, {1.0f} },
  { 512.0f, 0.997f, 0.96f, 8.0f, 0.0f, 1, 1, {3000.0f}, {0.7f}, {1.0f} },
  { 64.0f, 0.999f, 0.96f, 4.0f, 0.0f, 2, 1, {5500.0f}, {0.6f}, {1.0f} },
  { 32.0f, 0.9985f, 0.95f, 1.0f, 0.05f, 2, 3, {2300.0f, 5600.0f, 8100.0f}, {0.96f, 0.99f, 0.99f}, {0.1f, 0.8f, 1.0f} },
  { 32.0f, 0.9994f, 0.97f, 1.0f, 0.03f, 2, 5, {2500.0f, 5300.0f, 6500.0f, 8300.0f, 9800.0f}, {0.99f, 0.99f, 0.99f, 0.99f, 0.99f}, {1.0f, 1.0f, 1.0f, 0.5f, 0.3f} },
  { 1.2f, 0.9999f, 0.9f, 0.4f, 0.2f, 0, 3, {2800.0f, 2240.0f, 3360.0f}, {0.995f, 0.995f, 0.995f}, {1.0f, 1.0f, 1.0f} },
  { 128.0f, 0.999f, 0.999f, 0.5f, 0.0f, 2, 1, {4500.0f}, {0.6f}, {1.0f} },
  { 48.0f, 0.999f, 0.97f, 0.28f, 0.0f, 2, 5, {370.0f, 1025.0f, 1424.0f, 2149.0f, 3596.0f}, {0.99f, 0.992f, 0.992f, 0.992f, 0.992f}, {1.0f, 1.8f, 1.8f, 1.8f, 1.8f} },
  { 2.0f, 0.998f, 0.96f, 6.0f, 0.0f, 2, 1, {5500.0f}, {0.6f}, {1.0f} },
  { 7.0f, 0.99806f, 0.95f, 4.0f, 0.0f, 1, 1, {800.0f}, {0.95f}, {1.0f} },
  { 23.0f, 0.9965f, 0.98f, 4.0f, 0.11f, 2, 1, {6460.0f}, {0.932f}, {1.0f} },
  { 1600.0f, 0.99586f, 0.98f, 2.2f, 0.18f, 2, 1, {9000.0f}, {0.843f}, {1.0f} },
  { 3.0f, 0.9995f, 0.97f, 0.8f, 0.0f, 2, 4, {2123.0f, 4518.0f, 8856.0f, 10753.0f}, {0.997f, 0.997f, 0.997f, 0.997f}, {1.0f, 0.8f, 0.6f, 0.4f} },
  { 3.0f, 0.9995f, 0.97f, 0.45f, 0.0f, 2, 7, {2123.0f, 4518.0f, 8856.0f, 10753.0f, 11000.0f, 5200.0f, 3835.0f}, {0.997f, 0.997f, 0.997f, 0.997f, 0.999f, 0.999f, 0.999f}, {1.0f, 0.8f, 0.6f, 0.4f, 1.0f, 0.8f, 0.5f} },
  { 128.0f, 0.999f, 0.95f, 0.7f, 0.0f, 2, 2, {2500.0f, 4000.0f}, {0.97f, 0.97f}, {1.0f, 1.0f} },
  { 128.0f, 0.999f, 0.95f, 0.7f, 0.0f, 2, 2, {3200.0f, 8000.0f}, {0.99f, 0.992f}, {1.0f, 1.0f} },
  { 10.0f, 0.996f, 0.95f, 1.0f, 0.0f, 2, 3, {450.0f, 600.0f, 750.0f}, {0.9985f, 0.9985f, 0.9985f}, {1.0f, 1.0f, 1.0f} },
  { 1.2f, 0.9999f, 0.95f, 1.5f, 0.0f, 2, 7, {1046.6f, 1174.8f, 1397.0f, 1568.0f, 1760.0f, 2093.3f, 2350.0f}, {0.996f, 0.996f, 0.996f, 0.996f, 0.996f, 0.996f, 0.996f}, {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f} }
};
static inline float shaker_random(uint32_t* seed) { *seed = *seed * 1664525u + 1013904223u; return (float)(*seed >> 8) / 16777216.0f; }
state:
    float energy, sound;
    float a1[7], a2[7], y1[7], y2[7];
    float freq[7], level[7];                                // for water, where each drop is a new tone
    float x1, x2;
    float gain, chance, decay, fade, steps;
    float teeth;                                            // left of the ones that are scraped over
    uint32_t seed;
    int was_open, last_kind;
init:
    s.seed = 1u + copy_seed;
    s.last_kind = -1;
block:
    int now = (int)fminf(fmaxf(kind + 0.5f,0.0f),17.0f);
    const shaker_kind* k = &shaker_kinds[now];
    float objects = fmaxf(k->objects * many,1.1f), rate = 44100.0f / sr;
    if (now != s.last_kind) {                               // begin with silence
      s.energy = s.sound = s.teeth = s.x1 = s.x2 = 0.0f;
      for (int i=0; i<7; i++) s.y1[i] = s.y2[i] = s.level[i] = 0.0f;
      s.last_kind = now;
    }
    s.steps = powf(2.0f,tune / 12.0f);
    s.chance = fminf(objects / 1024.0f,0.7f) * rate;
    s.gain = 0.5f * k->gain * logf(objects) / objects;
    if (k->shape == 0) s.gain *= sinf(6.2831853f * k->freq[0] / sr) / sinf(6.2831853f * k->freq[0] / 44100.0f);     // the others are as loud at all sample rates
    s.decay = powf(k->decay,rate / ring);
    s.fade = powf(k->sound,rate);
    for (int i=0; i<k->count; i++) {
      float radius = powf(k->radius[i],rate);
      if (now != 16) s.freq[i] = k->freq[i];
      s.a1[i] = 2.0f * radius * cosf(6.2831853f * fminf(s.freq[i] * s.steps / sr,0.45f));
      s.a2[i] = radius * radius;
    }
sample:
    const shaker_kind* k = &shaker_kinds[s.last_kind];
    int is_scraped = (s.last_kind == 14) || (s.last_kind == 15);
    int only = -1;
    float in = 0.0f, sum = 0.0f;
    if ((gate > 0.5f) && !s.was_open) {
      if (is_scraped) s.teeth = 12.0f * ring;
      else s.energy = fminf(s.energy + force,1.0f);
    }
    s.was_open = (gate > 0.5f);
    if (is_scraped) {
      if (fabsf(move) > 0.001f) s.teeth = fmaxf(s.teeth,1.0f);
      if (s.teeth > 0.0f) {
        s.energy -= (0.0004f + 0.002f * s.energy) * (44100.0f / sr) * (0.3f + force + fabsf(move));
        if (s.energy < 0.0f) { s.energy = 1.0f; s.teeth -= 1.0f; }
      }
      else s.energy = 0.0f;
    }
    else s.energy = fmaxf(s.energy * s.decay,fminf(fabsf(move) * force,1.0f));
    if (s.energy > 0.001f) {
      int is_hit = (shaker_random(&s.seed) < s.chance);
      if (is_scraped) {
        if (is_hit) s.sound += s.energy * s.energy * force;
        in = s.sound * (2.0f * shaker_random(&s.seed) - 1.0f) * s.energy;
      }
      else if (is_hit) {
        s.sound += s.energy;
        in = s.sound;
        if (s.last_kind == 16) {                            // a drop
          int i = (int)(shaker_random(&s.seed) * 2.99f);
          if (s.level[i] < 0.01f) {
            s.freq[i] = 600.0f * (0.75f + 0.25f * (float)i + 0.25f * (2.0f * shaker_random(&s.seed) - 1.0f));
            s.level[i] = shaker_random(&s.seed);
          }
        }
        for (int i=0; (k->vary > 0.0f) && (i<k->count); i++) {
          float hz = k->freq[i] * s.steps * (1.0f + k->vary * (2.0f * shaker_random(&s.seed) - 1.0f));
          s.a1[i] = 2.0f * sqrtf(s.a2[i]) * cosf(6.2831853f * fminf(hz / sr,0.45f));
        }
        if (s.last_kind == 17) only = (int)(shaker_random(&s.seed) * 6.99f);      // one of the tubes
      }
    }
    s.sound *= s.fade;
    for (int i=0; i<k->count; i++) {
      float level = k->level[i];
      if (s.last_kind == 16) {                              // a drop goes up while it fades
        s.level[i] *= 1.0f - 0.0015f * 44100.0f / sr;
        s.freq[i] *= 1.0f + 0.0001f * 44100.0f / sr * (s.level[i] > 0.001f ? 1.0f : 0.0f);
        level = s.level[i];
      }
      if ((only >= 0) && (i != only)) level = 0.0f;
      float y = in * level * s.gain + s.a1[i] * s.y1[i] - s.a2[i] * s.y2[i];
      s.y2[i] = s.y1[i];
      s.y1[i] = y;
      sum += y;
    }
    out = (k->shape == 0) ? sum : (k->shape == 1) ? sum - s.x1 : sum - s.x2;
    s.x2 = s.x1;
    s.x1 = sum;
