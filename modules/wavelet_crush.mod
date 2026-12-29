# breaks the sound like a file with something wrong in it. it is split into octaves with wavelets, and then each octave can be made
# of fewer steps, fall out, or play the last piece again, by chance. move sends the octaves up or down to where others should be

module wavelet_crush
group effects
uses wavelets
latency 0.025 or 0.01 0.045 0.09       # 0.01 is square, like old computers. a longer one is rounder
tail latency + piece * 0.001f
main crush lose again
in signal left
in signal right = left
in param crush = 0.4                                       # fewer steps. first what is soft disappears, and then nearly everything
in param lose = 0.15                                       # the chance that an octave falls out
in param again = 0.15                                      # the chance that it plays its last piece again
in param piece = 90 min 10 max 500 unit ms scale log       # how long it lasts each time
in param move = 0 min -4 max 4 show whole                  # so many octaves up or down
in param mix = 1 smooth 0.01
out signal left_out
out signal right_out
state:
    wavelets_sound sound[2];
    float past[2][262144];                // the numbers of the last pieces, one block after the other
    float before[2][65536];               // the sound itself, as late as the rest
    float gain[wavelets_levels + 1];
    int what[wavelets_levels + 1];        // 0 plays, 1 is gone, 2 plays the last piece again
    int back;                             // so many blocks since the last piece
    int left_over;                        // blocks until the next one
    uint32_t block;
    uint32_t pos;
    uint32_t late;
    uint32_t random;
include:
    static float wavelet_crush_random(uint32_t* seed) { *seed = *seed * 1664525u + 1013904223u; return (float)(*seed >> 8) / 16777216.0f; }
init:
    wavelets_start(&s.sound[0],latency,sr);
    wavelets_start(&s.sound[1],latency,sr);
    s.late = (uint32_t)(latency * sr);
    if (s.late > 65535u) s.late = 65535u;
    s.random = 1u;
    for (int i=0; i<=wavelets_levels; i++) s.gain[i] = 1.0f;
sample:
    float wet[2];
    const int is_new = wavelets_next(&s.sound[0],left,&wet[0]);
    wavelets_next(&s.sound[1],right,&wet[1]);
    if (is_new) {
      const int size = s.sound[0].size, levels = s.sound[0].levels, room = 262144 / size;
      if (--s.left_over < 0) {                                                 // a new piece
        s.back = (int)fminf(fmaxf(roundf(piece * 0.001f * sr / (float)size),1.0f),(float)(room - 1));
        s.left_over = s.back - 1;
        for (int i=0; i<=levels; i++) {
          const float chance = wavelet_crush_random(&s.random);
          s.what[i] = (chance < lose) ? 1 : (chance < lose + again) ? 2 : 0;
        }
      }
      const float step = (crush > 0.0f) ? powf(10.0f,(crush * 54.0f - 66.0f) / 20.0f) : 0.0f;
      const int up = (int)lroundf(move);
      for (int j=0; j<2; j++) {
        wavelets_sound* w = &s.sound[j];
        float* past = s.past[j] + (size_t)(s.block % (uint32_t)room) * (size_t)size;
        const float* old = s.past[j] + (size_t)((s.block + (uint32_t)(room - s.back)) % (uint32_t)room) * (size_t)size;
        past[0] = w->list[0][0];                                               // octave i begins at number count[i] in a block
        for (int i=1; i<=levels; i++) memcpy(past + w->count[i],w->list[i],sizeof(float) * (size_t)w->count[i]);
        for (int i=0; i<=levels; i++) {
          const int from = i - up, count = w->count[i];
          float* list = w->list[i];
          if ((from < 0) || (from > levels)) { memset(list,0,sizeof(float) * (size_t)count); continue; }
          const float want = (s.what[from] == 1) ? 0.0f : 1.0f, first = s.gain[from], large = wavelets_large(w,i) * step;
          const int source = w->count[from];
          const float* x = ((s.what[from] == 2) ? old : past) + (from ? source : 0);
          for (int k=0; k<count; k++) {
            float y = 0.0f;
            if (source > count) y = x[k * (source / count)] * sqrtf((float)(source / count));
            else if (k % (count / source) == 0) y = x[k / (count / source)];
            if (step > 0.0f) y = truncf(y / large) * large + ((fabsf(y) >= large) ? ((y > 0.0f) ? 0.5f : -0.5f) * large : 0.0f);
            list[k] = y * (first + (want - first) * (float)(k + 1) / (float)count);
          }
        }
        if (j) for (int i=0; i<=levels; i++) s.gain[i] = (s.what[i] == 1) ? 0.0f : 1.0f;
      }
      s.block++;
      wavelets_finish(&s.sound[0]);
      wavelets_finish(&s.sound[1]);
    }
    s.before[0][s.pos & 65535u] = left;
    s.before[1][s.pos & 65535u] = right;
    left_out = s.before[0][(s.pos - s.late) & 65535u] * (1.0f - mix) + wet[0] * mix;
    right_out = s.before[1][(s.pos - s.late) & 65535u] * (1.0f - mix) + wet[1] * mix;
    s.pos++;
